#include "audio_engine.h"

#include <mmdeviceapi.h>
#include <audioclient.h>
#include <functiondiscoverykeys_devpkey.h>
#include <avrt.h>
#include <ksmedia.h>
#include <cmath>
#include <cstring>

namespace flux {

namespace {

class DeviceNotificationClient final : public IMMNotificationClient {
public:
    explicit DeviceNotificationClient(AudioEngine* owner) : owner_(owner) {}

    ULONG STDMETHODCALLTYPE AddRef() override {
        return InterlockedIncrement(&refCount_);
    }
    ULONG STDMETHODCALLTYPE Release() override {
        ULONG r = InterlockedDecrement(&refCount_);
        if (r == 0) delete this;
        return r;
    }
    HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppv) override {
        if (!ppv) return E_POINTER;
        if (riid == IID_IUnknown || riid == __uuidof(IMMNotificationClient)) {
            *ppv = static_cast<IMMNotificationClient*>(this);
            AddRef();
            return S_OK;
        }
        *ppv = nullptr;
        return E_NOINTERFACE;
    }

    HRESULT STDMETHODCALLTYPE OnDeviceStateChanged(LPCWSTR, DWORD) override {
        owner_->NotifyDefaultDeviceChanged();
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnDeviceAdded(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDeviceRemoved(LPCWSTR) override { return S_OK; }
    HRESULT STDMETHODCALLTYPE OnDefaultDeviceChanged(EDataFlow flow, ERole role, LPCWSTR) override {
        if (flow == eRender && (role == eConsole || role == eMultimedia)) {
            owner_->NotifyDefaultDeviceChanged();
        }
        return S_OK;
    }
    HRESULT STDMETHODCALLTYPE OnPropertyValueChanged(LPCWSTR, const PROPERTYKEY) override { return S_OK; }

private:
    AudioEngine* owner_;
    LONG refCount_ = 1;
};

template <typename T>
void SafeRelease(T*& ptr) {
    if (ptr) {
        ptr->Release();
        ptr = nullptr;
    }
}

std::wstring QueryDeviceFriendlyName(IMMDevice* device) {
    if (!device) return L"Unknown Audio Device";
    IPropertyStore* store = nullptr;
    std::wstring result = L"System Audio (WASAPI Loopback)";
    if (SUCCEEDED(device->OpenPropertyStore(STGM_READ, &store)) && store) {
        PROPVARIANT varName;
        PropVariantInit(&varName);
        if (SUCCEEDED(store->GetValue(PKEY_Device_FriendlyName, &varName))) {
            if (varName.vt == VT_LPWSTR && varName.pwszVal) {
                result = varName.pwszVal;
            }
        }
        PropVariantClear(&varName);
        store->Release();
    }
    return result;
}

} // namespace

AudioEngine::AudioEngine() {
    InitFftTables();
    fluxHist_.fill(0.05f);
    ibiHist_.fill(0.5f);
}

AudioEngine::~AudioEngine() {
    Stop();
}

void AudioEngine::InitFftTables() {
    for (int i = 0; i < kFftSize; ++i) {
        hannWindow_[i] = 0.5f * (1.0f - std::cos(kTwoPi * (float)i / (float)(kFftSize - 1)));
    }
    int bits = 0;
    while ((1 << bits) < kFftSize) ++bits;
    for (int i = 0; i < kFftSize; ++i) {
        int r = 0;
        for (int b = 0; b < bits; ++b) {
            if (i & (1 << b)) r |= (1 << (bits - 1 - b));
        }
        bitRev_[i] = r;
    }
    for (int i = 0; i < kFftSize / 2; ++i) {
        float angle = -kTwoPi * (float)i / (float)kFftSize;
        twiddleCos_[i] = std::cos(angle);
        twiddleSin_[i] = std::sin(angle);
    }
}

bool AudioEngine::Start() {
    if (running_.exchange(true)) return true;
    thread_ = std::thread(&AudioEngine::CaptureThreadMain, this);
    return true;
}

void AudioEngine::Stop() {
    if (!running_.exchange(false)) return;
    if (thread_.joinable()) {
        thread_.join();
    }
}

void AudioEngine::SetSensitivity(float gain) {
    sensitivity_.store(std::clamp(gain, 0.25f, 4.0f), std::memory_order_relaxed);
}

void AudioEngine::NotifyDefaultDeviceChanged() {
    deviceChanged_.store(true, std::memory_order_release);
}

void AudioEngine::PushMonoSamples(const float* samples, size_t count) {
    if (!samples || count == 0) return;

    float maxAbs = 0.0f;
    for (size_t i = 0; i < count; ++i) {
        float a = std::fabs(samples[i]);
        if (a > maxAbs) maxAbs = a;
    }
    if (maxAbs > 0.0008f) {
        lastSignalTick_.store(GetTickCount64(), std::memory_order_relaxed);
    }

    std::lock_guard<std::mutex> lock(ringMutex_);
    for (size_t i = 0; i < count; ++i) {
        ringBuf_[ringWritePos_] = samples[i];
        ringWritePos_ = (ringWritePos_ + 1) & (kRingSize - 1);
    }
}

void AudioEngine::CaptureThreadMain() {
    HRESULT hrCom = CoInitializeEx(nullptr, COINIT_MULTITHREADED);

    DWORD taskIdx = 0;
    HANDLE mmcssHandle = AvSetMmThreadCharacteristicsW(L"Pro Audio", &taskIdx);

    IMMDeviceEnumerator* enumerator = nullptr;
    DeviceNotificationClient* notifier = nullptr;

    HRESULT hr = CoCreateInstance(
        __uuidof(MMDeviceEnumerator), nullptr, CLSCTX_ALL,
        __uuidof(IMMDeviceEnumerator), reinterpret_cast<void**>(&enumerator));

    if (SUCCEEDED(hr) && enumerator) {
        notifier = new DeviceNotificationClient(this);
        enumerator->RegisterEndpointNotificationCallback(notifier);
    }

    std::vector<float> monoScratch;
    monoScratch.reserve(4096);

    while (running_.load(std::memory_order_relaxed)) {
        if (!enumerator) {
            Sleep(250);
            continue;
        }

        deviceChanged_.store(false, std::memory_order_release);

        IMMDevice* device = nullptr;
        IAudioClient* audioClient = nullptr;
        IAudioCaptureClient* captureClient = nullptr;
        WAVEFORMATEX* mixFmt = nullptr;

        hr = enumerator->GetDefaultAudioEndpoint(eRender, eConsole, &device);
        if (FAILED(hr) || !device) {
            {
                std::lock_guard<std::mutex> lock(ringMutex_);
                currentDeviceName_ = L"No Active Audio Output";
            }
            Sleep(350);
            continue;
        }

        {
            std::wstring devName = QueryDeviceFriendlyName(device);
            std::lock_guard<std::mutex> lock(ringMutex_);
            currentDeviceName_ = devName;
        }

        hr = device->Activate(__uuidof(IAudioClient), CLSCTX_ALL, nullptr, reinterpret_cast<void**>(&audioClient));
        if (SUCCEEDED(hr) && audioClient) {
            hr = audioClient->GetMixFormat(&mixFmt);
        }

        if (SUCCEEDED(hr) && mixFmt) {
            sampleRate_.store(mixFmt->nSamplesPerSec, std::memory_order_relaxed);
            // 20ms buffer for low latency (~10ms effective)
            REFERENCE_TIME hnsRequestedDuration = 200000;
            hr = audioClient->Initialize(
                AUDCLNT_SHAREMODE_SHARED,
                AUDCLNT_STREAMFLAGS_LOOPBACK,
                hnsRequestedDuration,
                0,
                mixFmt,
                nullptr);
        }

        if (SUCCEEDED(hr)) {
            hr = audioClient->GetService(__uuidof(IAudioCaptureClient), reinterpret_cast<void**>(&captureClient));
        }

        if (SUCCEEDED(hr)) {
            hr = audioClient->Start();
        }

        bool isFloat = false;
        int channels = 2;
        int bitsPerSample = 32;
        if (mixFmt) {
            channels = (std::max)(1, (int)mixFmt->nChannels);
            bitsPerSample = mixFmt->wBitsPerSample;
            if (mixFmt->wFormatTag == WAVE_FORMAT_IEEE_FLOAT) {
                isFloat = true;
            } else if (mixFmt->wFormatTag == WAVE_FORMAT_EXTENSIBLE && mixFmt->cbSize >= 22) {
                auto* ext = reinterpret_cast<WAVEFORMATEXTENSIBLE*>(mixFmt);
                isFloat = (ext->SubFormat == KSDATAFORMAT_SUBTYPE_IEEE_FLOAT);
            }
        }

        if (SUCCEEDED(hr) && captureClient) {
            while (running_.load(std::memory_order_relaxed) &&
                   !deviceChanged_.load(std::memory_order_acquire)) {
                UINT32 packetLength = 0;
                hr = captureClient->GetNextPacketSize(&packetLength);
                if (FAILED(hr)) break;

                if (packetLength == 0) {
                    Sleep(4);
                    continue;
                }

                while (packetLength > 0 && running_.load(std::memory_order_relaxed)) {
                    BYTE* pData = nullptr;
                    UINT32 numFrames = 0;
                    DWORD flags = 0;
                    hr = captureClient->GetBuffer(&pData, &numFrames, &flags, nullptr, nullptr);
                    if (FAILED(hr)) break;

                    monoScratch.resize(numFrames);
                    if ((flags & AUDCLNT_BUFFERFLAGS_SILENT) || !pData) {
                        std::fill(monoScratch.begin(), monoScratch.end(), 0.0f);
                    } else if (isFloat && bitsPerSample == 32) {
                        const float* f = reinterpret_cast<const float*>(pData);
                        const float invCh = 1.0f / (float)channels;
                        for (UINT32 i = 0; i < numFrames; ++i) {
                            float sum = 0.0f;
                            for (int c = 0; c < channels; ++c) sum += f[i * channels + c];
                            monoScratch[i] = sum * invCh;
                        }
                    } else if (!isFloat && bitsPerSample == 16) {
                        const int16_t* s = reinterpret_cast<const int16_t*>(pData);
                        const float invScale = 1.0f / (32768.0f * (float)channels);
                        for (UINT32 i = 0; i < numFrames; ++i) {
                            float sum = 0.0f;
                            for (int c = 0; c < channels; ++c) sum += (float)s[i * channels + c];
                            monoScratch[i] = sum * invScale;
                        }
                    } else if (!isFloat && bitsPerSample == 32) {
                        const int32_t* s = reinterpret_cast<const int32_t*>(pData);
                        const float invScale = 1.0f / (2147483648.0f * (float)channels);
                        for (UINT32 i = 0; i < numFrames; ++i) {
                            float sum = 0.0f;
                            for (int c = 0; c < channels; ++c) sum += (float)s[i * channels + c];
                            monoScratch[i] = sum * invScale;
                        }
                    } else {
                        std::fill(monoScratch.begin(), monoScratch.end(), 0.0f);
                    }

                    PushMonoSamples(monoScratch.data(), numFrames);
                    captureClient->ReleaseBuffer(numFrames);

                    if (FAILED(captureClient->GetNextPacketSize(&packetLength))) {
                        packetLength = 0;
                        hr = E_FAIL;
                        break;
                    }
                }
                if (FAILED(hr)) break;
            }
            audioClient->Stop();
        }

        if (mixFmt) CoTaskMemFree(mixFmt);
        SafeRelease(captureClient);
        SafeRelease(audioClient);
        SafeRelease(device);

        if (running_.load(std::memory_order_relaxed)) {
            Sleep(120);
        }
    }

    if (enumerator && notifier) {
        enumerator->UnregisterEndpointNotificationCallback(notifier);
    }
    SafeRelease(notifier);
    SafeRelease(enumerator);

    if (mmcssHandle) AvRevertMmThreadCharacteristics(mmcssHandle);
    if (SUCCEEDED(hrCom)) CoUninitialize();
}

void AudioEngine::UpdateFrame(float dt, AudioSnapshot& outSnapshot) {
    float sr = (float)sampleRate_.load(std::memory_order_relaxed);
    if (sr < 8000.0f) sr = 48000.0f;
    ComputeFftAndFeatures(dt, sr, outSnapshot, true);
}

void AudioEngine::ProcessPcmForTest(const float* monoSamples, size_t count, float sampleRate, float dt, AudioSnapshot& outSnapshot) {
    sampleRate_.store((uint32_t)sampleRate, std::memory_order_relaxed);
    PushMonoSamples(monoSamples, count);
    ComputeFftAndFeatures(dt, sampleRate, outSnapshot, false);
}

void AudioEngine::ComputeFftAndFeatures(float dt, float sampleRate, AudioSnapshot& outSnapshot, bool allowIdleBreath) {
    dt = std::clamp(dt, 0.001f, 0.1f);
    idleTime_ += dt;

    // Copy latest kFftSize samples from ring buffer
    std::array<float, kFftSize> raw{};
    {
        std::lock_guard<std::mutex> lock(ringMutex_);
        outSnapshot.deviceName = currentDeviceName_;
        size_t start = (ringWritePos_ + kRingSize - kFftSize) & (kRingSize - 1);
        for (int i = 0; i < kFftSize; ++i) {
            raw[i] = ringBuf_[(start + i) & (kRingSize - 1)];
        }
    }

    uint64_t nowTick = GetTickCount64();
    uint64_t lastSig = lastSignalTick_.load(std::memory_order_relaxed);
    bool hasLiveSignal = (lastSig > 0) && ((nowTick - lastSig) < 2500ULL);
    if (!allowIdleBreath) hasLiveSignal = true;
    outSnapshot.hasSignal = hasLiveSignal;

    // Gentle calm ambient drift when completely silent (clean & minimal, never busy)
    if (!hasLiveSignal && allowIdleBreath) {
        for (int i = 0; i < kFftSize; ++i) {
            float t = (float)i / sampleRate + idleTime_;
            float breath = 0.5f + 0.5f * std::sin(idleTime_ * 0.55f);
            raw[i] = 0.025f * (0.35f + 0.65f * breath) * (
                std::sin(kTwoPi * 64.0f * t) * 0.70f +
                std::sin(kTwoPi * 196.0f * t) * 0.22f +
                std::sin(kTwoPi * 520.0f * t) * 0.08f);
        }
    }

    const float sens = sensitivity_.load(std::memory_order_relaxed);

    // Zero-crossing trigger search in first half for rock-steady MilkDrop oscilloscope
    int triggerIdx = 0;
    for (int i = 1; i < kFftSize / 2; ++i) {
        if (raw[i - 1] <= 0.0f && raw[i] > 0.0f) {
            triggerIdx = i;
            break;
        }
    }

    float waveLerp = 1.0f - std::exp(-dt * 34.0f);
    for (int i = 0; i < kAudioTexWidth; ++i) {
        float w = std::clamp(raw[triggerIdx + i] * sens * 1.35f, -1.0f, 1.0f);
        smoothWave_[i] += (w - smoothWave_[i]) * waveLerp;
    }

    // Apply Hann window + bit-reversed copy into FFT buffers
    for (int i = 0; i < kFftSize; ++i) {
        fftRe_[bitRev_[i]] = raw[i] * hannWindow_[i];
        fftIm_[bitRev_[i]] = 0.0f;
    }

    // Iterative Radix-2 Cooley-Tukey FFT
    for (int len = 2; len <= kFftSize; len <<= 1) {
        int half = len >> 1;
        int step = kFftSize / len;
        for (int i = 0; i < kFftSize; i += len) {
            int tw = 0;
            for (int j = 0; j < half; ++j) {
                float c = twiddleCos_[tw];
                float s = twiddleSin_[tw];
                tw += step;

                int uIdx = i + j;
                int vIdx = uIdx + half;
                float vr = fftRe_[vIdx] * c - fftIm_[vIdx] * s;
                float vi = fftRe_[vIdx] * s + fftIm_[vIdx] * c;

                fftRe_[vIdx] = fftRe_[uIdx] - vr;
                fftIm_[vIdx] = fftIm_[uIdx] - vi;
                fftRe_[uIdx] += vr;
                fftIm_[uIdx] += vi;
            }
        }
    }

    // Magnitude spectrum + spectral flux + band energies
    const int numBins = kFftSize / 2;
    const float hzPerBin = sampleRate / (float)kFftSize;
    const float invNorm = 2.0f / (float)kFftSize;

    std::array<float, kFftSize / 2> mag{};
    float bassSum = 0.0f; int bassCount = 0;
    float midSum = 0.0f;  int midCount = 0;
    float trebSum = 0.0f; int trebCount = 0;
    float weightedFreqSum = 0.0f;
    float totalMagSum = 1e-6f;
    float spectralFlux = 0.0f;

    for (int k = 1; k < numBins; ++k) {
        float m = std::sqrt(fftRe_[k] * fftRe_[k] + fftIm_[k] * fftIm_[k]) * invNorm;
        float freq = (float)k * hzPerBin;
        // Mild perceptual tilt so treble isn't drowned by bass
        float tilted = m * (1.0f + 0.35f * std::log2(1.0f + freq / 250.0f));
        mag[k] = tilted;

        // Weighted positive flux favoring kick & snare punch (30 Hz - 4 kHz)
        float diff = tilted - prevMag_[k];
        if (diff > 0.0f && freq >= 25.0f && freq <= 4500.0f) {
            float weight = (freq < 220.0f) ? 2.4f : 1.0f;
            spectralFlux += diff * weight;
        }
        prevMag_[k] = tilted;

        if (freq >= 20.0f && freq < 180.0f) {
            bassSum += m;
            ++bassCount;
        } else if (freq >= 180.0f && freq < 2200.0f) {
            midSum += tilted;
            ++midCount;
        } else if (freq >= 2200.0f && freq < 16000.0f) {
            trebSum += tilted;
            ++trebCount;
        }

        if (freq >= 30.0f && freq <= 12000.0f) {
            weightedFreqSum += freq * tilted;
            totalMagSum += tilted;
        }
    }

    float rawBass = (bassCount > 0 ? bassSum / (float)bassCount : 0.0f) * 9.5f * sens;
    float rawMid  = (midCount > 0 ? midSum / (float)midCount : 0.0f) * 12.5f * sens;
    float rawTreb = (trebCount > 0 ? trebSum / (float)trebCount : 0.0f) * 16.5f * sens;
    float rawVol  = rawBass * 0.48f + rawMid * 0.36f + rawTreb * 0.16f;

    // Adaptive AGC peak follower with dynamic contrast preservation (quiet stays calm, drops punch hard!)
    float peakInstant = (std::max)({rawBass, rawMid, rawTreb, 0.10f});
    if (peakInstant > peakAgc_) {
        peakAgc_ += (peakInstant - peakAgc_) * (1.0f - std::exp(-dt * 4.5f));
    } else {
        peakAgc_ += (peakInstant - peakAgc_) * (1.0f - std::exp(-dt * 0.28f));
    }
    peakAgc_ = std::clamp(peakAgc_, 0.16f, 4.5f);
    float agcScale = 1.0f / (0.28f + 0.72f * peakAgc_);

    // Soft noise-floor expansion so beats pop clearly against quiet sections
    auto expandDyn = [](float v) -> float {
        float x = std::clamp(v, 0.0f, 2.8f);
        if (x < 0.06f) return x * 0.35f;
        return std::clamp(std::pow(x, 1.18f) * 1.08f, 0.0f, 2.8f);
    };

    float nBass = expandDyn(rawBass * agcScale);
    float nMid  = expandDyn(rawMid  * agcScale);
    float nTreb = expandDyn(rawTreb * agcScale);
    float nVol  = expandDyn(rawVol  * agcScale);

    // Snappy attack, musical decay envelopes
    auto smoothBand = [dt](float& state, float target, float atk, float rel) {
        float rate = (target > state) ? atk : rel;
        state += (target - state) * (1.0f - std::exp(-dt * rate));
    };
    smoothBand(bassSmooth_, nBass, 46.0f, 12.5f);
    smoothBand(midSmooth_,  nMid,  38.0f, 13.0f);
    smoothBand(trebSmooth_, nTreb, 48.0f, 17.0f);
    smoothBand(volSmooth_,  nVol,  30.0f, 10.0f);

    // Slow MilkDrop-style baseline averages for *_att ratios
    float avgAlpha = 1.0f - std::exp(-dt * 0.65f);
    bassAvg_ = (std::max)(0.05f, bassAvg_ + (bassSmooth_ - bassAvg_) * avgAlpha);
    midAvg_  = (std::max)(0.05f, midAvg_  + (midSmooth_  - midAvg_)  * avgAlpha);
    trebAvg_ = (std::max)(0.05f, trebAvg_ + (trebSmooth_ - trebAvg_) * avgAlpha);
    volAvg_  = (std::max)(0.05f, volAvg_  + (volSmooth_  - volAvg_)  * avgAlpha);

    // Map 512 logarithmic spectrum bins (24 Hz -> 16.5 kHz) for GPU texture
    const float fMin = 24.0f;
    const float fMax = (std::min)(16500.0f, sampleRate * 0.45f);
    const float logRatio = std::log(fMax / fMin);
    float specAtk = 1.0f - std::exp(-dt * 40.0f);
    float specRel = 1.0f - std::exp(-dt * 11.0f);

    for (int i = 0; i < kAudioTexWidth; ++i) {
        float t = (float)i / (float)(kAudioTexWidth - 1);
        float freq = fMin * std::exp(t * logRatio);
        float binF = freq / hzPerBin;
        int b0 = std::clamp((int)binF, 1, numBins - 2);
        float frac = binF - (float)b0;
        float m = mag[b0] * (1.0f - frac) + mag[b0 + 1] * frac;
        // Perceptual log compression -> 0..1
        float val = std::log1p(m * 28.0f * sens * agcScale) / std::log1p(14.0f);
        val = std::clamp(val, 0.0f, 1.0f);

        float alpha = (val > smoothSpec_[i]) ? specAtk : specRel;
        smoothSpec_[i] += (val - smoothSpec_[i]) * alpha;
    }

    // Spectral flux adaptive beat detector
    fluxHist_[fluxIdx_] = spectralFlux;
    fluxIdx_ = (fluxIdx_ + 1) % kFluxHist;

    float fluxMean = 0.0f;
    for (float v : fluxHist_) fluxMean += v;
    fluxMean /= (float)kFluxHist;

    float fluxVar = 0.0f;
    for (float v : fluxHist_) {
        float d = v - fluxMean;
        fluxVar += d * d;
    }
    float fluxStd = std::sqrt(fluxVar / (float)kFluxHist);

    timeSinceBeat_ += dt;
    bool triggered = false;
    float threshold = fluxMean + 1.45f * fluxStd + 0.015f;
    float bassRatio = bassSmooth_ / (std::max)(0.05f, bassAvg_);

    if (hasLiveSignal && timeSinceBeat_ >= 0.20f &&
        ((spectralFlux > threshold && bassRatio > 1.15f) ||
         (bassRatio > 1.55f && bassSmooth_ > 0.35f && spectralFlux > fluxMean * 1.15f))) {
        triggered = true;
        beatEnvelope_ = 1.0f;

        if (timeSinceBeat_ >= 0.28f && timeSinceBeat_ <= 1.25f) {
            ibiHist_[ibiIdx_] = timeSinceBeat_;
            ibiIdx_ = (ibiIdx_ + 1) % kIbiHist;
            ibiCount_ = (std::min)(kIbiHist, ibiCount_ + 1);

            std::array<float, kIbiHist> sorted = ibiHist_;
            std::sort(sorted.begin(), sorted.begin() + ibiCount_);
            float medianIbi = sorted[ibiCount_ / 2];
            float rawBpm = 60.0f / (std::max)(0.25f, medianIbi);
            while (rawBpm < 72.0f) rawBpm *= 2.0f;
            while (rawBpm > 175.0f) rawBpm *= 0.5f;
            bpmEstimate_ += (rawBpm - bpmEstimate_) * 0.25f;
        }
        timeSinceBeat_ = 0.0f;
        beatPhase_ = 0.0f;
    } else {
        beatEnvelope_ *= std::exp(-dt * 8.5f);
        beatPhase_ = std::fmod(beatPhase_ + dt * (bpmEstimate_ / 60.0f), 1.0f);
    }

    float centroidHz = weightedFreqSum / totalMagSum;
    float centroidNorm = std::clamp((std::log2((std::max)(40.0f, centroidHz)) - 5.3f) / 8.0f, 0.0f, 1.0f);

    outSnapshot.bass = std::clamp(bassSmooth_, 0.0f, 2.5f);
    outSnapshot.mid = std::clamp(midSmooth_, 0.0f, 2.5f);
    outSnapshot.treb = std::clamp(trebSmooth_, 0.0f, 2.5f);
    outSnapshot.vol = std::clamp(volSmooth_, 0.0f, 2.5f);
    outSnapshot.bassAtt = std::clamp(bassSmooth_ / bassAvg_, 0.0f, 3.0f);
    outSnapshot.midAtt = std::clamp(midSmooth_ / midAvg_, 0.0f, 3.0f);
    outSnapshot.trebAtt = std::clamp(trebSmooth_ / trebAvg_, 0.0f, 3.0f);
    outSnapshot.volAtt = std::clamp(volSmooth_ / volAvg_, 0.0f, 3.0f);
    outSnapshot.beat = beatEnvelope_;
    outSnapshot.beatPhase = beatPhase_;
    outSnapshot.bpm = bpmEstimate_;
    outSnapshot.centroid = centroidNorm;
    outSnapshot.energyPeak = peakAgc_;
    outSnapshot.beatTriggered = triggered;
    outSnapshot.spectrum = smoothSpec_;
    outSnapshot.waveform = smoothWave_;
}

} // namespace flux
