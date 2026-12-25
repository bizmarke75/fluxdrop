#pragma once

#include "common.h"
#include <atomic>
#include <mutex>
#include <thread>
#include <complex>

namespace flux {

class AudioEngine {
public:
    AudioEngine();
    ~AudioEngine();

    bool Start();
    void Stop();

    void SetSensitivity(float gain);
    float GetSensitivity() const { return sensitivity_.load(std::memory_order_relaxed); }

    // Called once per render frame to advance envelopes, FFT, and beat detector.
    void UpdateFrame(float dt, AudioSnapshot& outSnapshot);

    // Deterministic offline test helper for --verify mode.
    void ProcessPcmForTest(const float* monoSamples, size_t count, float sampleRate, float dt, AudioSnapshot& outSnapshot);

    void NotifyDefaultDeviceChanged();

private:
    static constexpr int kFftSize = 1024;
    static constexpr int kRingSize = 4096;

    void CaptureThreadMain();
    void PushMonoSamples(const float* samples, size_t count);
    void ComputeFftAndFeatures(float dt, float sampleRate, AudioSnapshot& outSnapshot, bool allowIdleBreath);
    void InitFftTables();

    std::thread thread_;
    std::atomic<bool> running_{false};
    std::atomic<bool> deviceChanged_{false};
    std::atomic<float> sensitivity_{1.15f};
    std::atomic<uint32_t> sampleRate_{48000};
    std::atomic<uint64_t> lastSignalTick_{0};

    std::mutex ringMutex_;
    std::array<float, kRingSize> ringBuf_{};
    size_t ringWritePos_ = 0;
    std::wstring currentDeviceName_ = L"Initializing WASAPI Loopback...";

    // FFT tables & scratch buffers
    std::array<float, kFftSize> hannWindow_{};
    std::array<int, kFftSize> bitRev_{};
    std::array<float, kFftSize / 2> twiddleCos_{};
    std::array<float, kFftSize / 2> twiddleSin_{};
    std::array<float, kFftSize> fftRe_{};
    std::array<float, kFftSize> fftIm_{};
    std::array<float, kFftSize / 2> prevMag_{};

    // Smoothed visual spectrum & waveform
    std::array<float, kAudioTexWidth> smoothSpec_{};
    std::array<float, kAudioTexWidth> smoothWave_{};

    // Rolling MilkDrop AGC + beat detector state
    float bassAvg_ = 0.12f;
    float midAvg_ = 0.10f;
    float trebAvg_ = 0.08f;
    float volAvg_ = 0.10f;
    float peakAgc_ = 0.25f;

    float bassSmooth_ = 0.0f;
    float midSmooth_ = 0.0f;
    float trebSmooth_ = 0.0f;
    float volSmooth_ = 0.0f;

    // Spectral flux ring for adaptive onset thresholding
    static constexpr int kFluxHist = 43;
    std::array<float, kFluxHist> fluxHist_{};
    int fluxIdx_ = 0;
    float timeSinceBeat_ = 1.0f;
    float beatEnvelope_ = 0.0f;
    float beatPhase_ = 0.0f;
    float bpmEstimate_ = 120.0f;
    float idleTime_ = 0.0f;

    static constexpr int kIbiHist = 8;
    std::array<float, kIbiHist> ibiHist_{};
    int ibiCount_ = 0;
    int ibiIdx_ = 0;
};

} // namespace flux
