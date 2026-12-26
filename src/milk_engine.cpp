#include "milk_engine.h"

#include <fstream>
#include <sstream>
#include <cctype>
#include <cmath>
#include <cstdlib>

namespace flux {

struct MilkExprNode {
    enum class Kind { Number, Var, UnaryNeg, UnaryNot, Binary, Call } kind = Kind::Number;
    float numVal = 0.0f;
    std::string name;
    char op = 0;
    std::vector<std::shared_ptr<MilkExprNode>> args;
};

namespace {

std::string TrimStr(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

std::string StripInlineComment(const std::string& s) {
    size_t pos = s.find("//");
    return (pos != std::string::npos) ? s.substr(0, pos) : s;
}

std::string ToLowerAscii(std::string s) {
    for (char& c : s) c = (char)std::tolower((unsigned char)c);
    return s;
}

class ExprParser {
public:
    explicit ExprParser(const std::string& src) : s_(src) {}
    std::shared_ptr<MilkExprNode> ParseExpr() { return ParseAddSub(); }

private:
    void SkipWs() { while (pos_ < s_.size() && std::isspace((unsigned char)s_[pos_])) ++pos_; }
    char Peek() { SkipWs(); return (pos_ < s_.size()) ? s_[pos_] : '\0'; }
    bool Match(char c) { if (Peek() == c) { ++pos_; return true; } return false; }

    std::shared_ptr<MilkExprNode> ParseAddSub() {
        auto lhs = ParseMulDiv();
        while (true) {
            char c = Peek();
            if (c == '+' || c == '-') {
                ++pos_;
                auto rhs = ParseMulDiv();
                auto n = std::make_shared<MilkExprNode>();
                n->kind = MilkExprNode::Kind::Binary; n->op = c; n->args = { lhs, rhs };
                lhs = n;
            } else break;
        }
        return lhs;
    }

    std::shared_ptr<MilkExprNode> ParseMulDiv() {
        auto lhs = ParsePow();
        while (true) {
            char c = Peek();
            if (c == '*' || c == '/' || c == '%' || c == '&' || c == '|') {
                ++pos_;
                auto rhs = ParsePow();
                auto n = std::make_shared<MilkExprNode>();
                n->kind = MilkExprNode::Kind::Binary; n->op = c; n->args = { lhs, rhs };
                lhs = n;
            } else break;
        }
        return lhs;
    }

    std::shared_ptr<MilkExprNode> ParsePow() {
        auto lhs = ParseUnary();
        if (Match('^')) {
            auto rhs = ParseUnary();
            auto n = std::make_shared<MilkExprNode>();
            n->kind = MilkExprNode::Kind::Binary; n->op = '^'; n->args = { lhs, rhs };
            return n;
        }
        return lhs;
    }

    std::shared_ptr<MilkExprNode> ParseUnary() {
        char c = Peek();
        if (c == '-') {
            ++pos_;
            auto n = std::make_shared<MilkExprNode>();
            n->kind = MilkExprNode::Kind::UnaryNeg; n->args = { ParseUnary() };
            return n;
        }
        if (c == '+') { ++pos_; return ParseUnary(); }
        if (c == '!') {
            ++pos_;
            auto n = std::make_shared<MilkExprNode>();
            n->kind = MilkExprNode::Kind::UnaryNot; n->args = { ParseUnary() };
            return n;
        }
        return ParsePrimary();
    }

    std::shared_ptr<MilkExprNode> ParsePrimary() {
        SkipWs();
        if (Match('(')) {
            auto e = ParseExpr();
            Match(')');
            return e;
        }
        if (pos_ < s_.size() && (std::isdigit((unsigned char)s_[pos_]) || s_[pos_] == '.')) {
            size_t start = pos_;
            while (pos_ < s_.size() && (std::isdigit((unsigned char)s_[pos_]) || s_[pos_] == '.')) ++pos_;
            if (pos_ < s_.size() && (s_[pos_] == 'e' || s_[pos_] == 'E')) {
                ++pos_;
                if (pos_ < s_.size() && (s_[pos_] == '+' || s_[pos_] == '-')) ++pos_;
                while (pos_ < s_.size() && std::isdigit((unsigned char)s_[pos_])) ++pos_;
            }
            auto n = std::make_shared<MilkExprNode>();
            n->kind = MilkExprNode::Kind::Number;
            try { n->numVal = std::stof(s_.substr(start, pos_ - start)); } catch (...) { n->numVal = 0.0f; }
            return n;
        }
        if (pos_ < s_.size() && (std::isalpha((unsigned char)s_[pos_]) || s_[pos_] == '_')) {
            size_t start = pos_;
            while (pos_ < s_.size() && (std::isalnum((unsigned char)s_[pos_]) || s_[pos_] == '_')) ++pos_;
            std::string ident = ToLowerAscii(s_.substr(start, pos_ - start));
            if (Match('(')) {
                auto n = std::make_shared<MilkExprNode>();
                n->kind = MilkExprNode::Kind::Call; n->name = ident;
                if (!Match(')')) {
                    while (true) {
                        n->args.push_back(ParseExpr());
                        if (!Match(',')) break;
                    }
                    Match(')');
                }
                return n;
            }
            auto n = std::make_shared<MilkExprNode>();
            n->kind = MilkExprNode::Kind::Var; n->name = ident;
            return n;
        }
        auto zero = std::make_shared<MilkExprNode>();
        zero->kind = MilkExprNode::Kind::Number; zero->numVal = 0.0f;
        return zero;
    }

    const std::string& s_;
    size_t pos_ = 0;
};

void ParseEquationBlock(const std::string& block, std::vector<MilkStatement>& outStmts) {
    std::string clean = StripInlineComment(block);
    size_t start = 0;
    while (start < clean.size()) {
        size_t semi = clean.find(';', start);
        std::string stmtStr = (semi == std::string::npos) ? clean.substr(start) : clean.substr(start, semi - start);
        start = (semi == std::string::npos) ? clean.size() : semi + 1;

        stmtStr = TrimStr(stmtStr);
        if (stmtStr.empty()) continue;

        size_t eq = stmtStr.find('=');
        if (eq == std::string::npos || eq == 0) continue;
        if (eq + 1 < stmtStr.size() && stmtStr[eq + 1] == '=') continue;

        std::string lhs = ToLowerAscii(TrimStr(stmtStr.substr(0, eq)));
        std::string rhs = TrimStr(stmtStr.substr(eq + 1));
        if (lhs.empty() || rhs.empty()) continue;

        ExprParser parser(rhs);
        auto node = parser.ParseExpr();
        if (node) outStmts.push_back({ lhs, node });
    }
}

float EvalNode(const MilkExprNode* n, const std::unordered_map<std::string, float>& vars) {
    if (!n) return 0.0f;
    switch (n->kind) {
        case MilkExprNode::Kind::Number: return n->numVal;
        case MilkExprNode::Kind::Var: {
            auto it = vars.find(n->name);
            return (it != vars.end()) ? it->second : 0.0f;
        }
        case MilkExprNode::Kind::UnaryNeg: return -EvalNode(n->args[0].get(), vars);
        case MilkExprNode::Kind::UnaryNot: return (std::fabs(EvalNode(n->args[0].get(), vars)) < 1e-6f) ? 1.0f : 0.0f;
        case MilkExprNode::Kind::Binary: {
            float a = EvalNode(n->args[0].get(), vars);
            float b = EvalNode(n->args[1].get(), vars);
            switch (n->op) {
                case '+': return a + b;
                case '-': return a - b;
                case '*': return a * b;
                case '/': return (std::fabs(b) > 1e-6f) ? (a / b) : 0.0f;
                case '%': return (std::fabs(b) > 1e-6f) ? std::fmod(a, b) : 0.0f;
                case '^': return std::pow((std::max)(0.00001f, std::fabs(a)), b);
                case '&': return (float)((int)a & (int)b);
                case '|': return (float)((int)a | (int)b);
                default:  return 0.0f;
            }
        }
        case MilkExprNode::Kind::Call: {
            auto arg = [&](size_t idx) -> float {
                return (idx < n->args.size()) ? EvalNode(n->args[idx].get(), vars) : 0.0f;
            };
            const std::string& fn = n->name;
            if (fn == "sin") return std::sin(arg(0));
            if (fn == "cos") return std::cos(arg(0));
            if (fn == "tan") return std::tan(arg(0));
            if (fn == "asin") return std::asin(std::clamp(arg(0), -1.0f, 1.0f));
            if (fn == "acos") return std::acos(std::clamp(arg(0), -1.0f, 1.0f));
            if (fn == "atan") return std::atan(arg(0));
            if (fn == "atan2") return std::atan2(arg(0), arg(1));
            if (fn == "abs") return std::fabs(arg(0));
            if (fn == "sqrt") return std::sqrt((std::max)(0.0f, arg(0)));
            if (fn == "pow") return std::pow((std::max)(0.00001f, std::fabs(arg(0))), arg(1));
            if (fn == "exp") return std::exp(std::clamp(arg(0), -20.0f, 20.0f));
            if (fn == "log") return std::log((std::max)(1e-6f, arg(0)));
            if (fn == "log10") return std::log10((std::max)(1e-6f, arg(0)));
            if (fn == "sqr") { float v = arg(0); return v * v; }
            if (fn == "min") return (std::min)(arg(0), arg(1));
            if (fn == "max") return (std::max)(arg(0), arg(1));
            if (fn == "int") return std::floor(arg(0));
            if (fn == "sign") { float v = arg(0); return (v > 0.0f) ? 1.0f : ((v < 0.0f) ? -1.0f : 0.0f); }
            if (fn == "if") return (std::fabs(arg(0)) > 1e-6f) ? arg(1) : arg(2);
            if (fn == "above") return (arg(0) > arg(1)) ? 1.0f : 0.0f;
            if (fn == "below") return (arg(0) < arg(1)) ? 1.0f : 0.0f;
            if (fn == "equal") return (std::fabs(arg(0) - arg(1)) < 1e-5f) ? 1.0f : 0.0f;
            if (fn == "bnot") return (std::fabs(arg(0)) < 1e-6f) ? 1.0f : 0.0f;
            if (fn == "bor") return (std::fabs(arg(0)) > 1e-6f || std::fabs(arg(1)) > 1e-6f) ? 1.0f : 0.0f;
            if (fn == "band") return (std::fabs(arg(0)) > 1e-6f && std::fabs(arg(1)) > 1e-6f) ? 1.0f : 0.0f;
            if (fn == "sigmoid") {
                float x = arg(0), t = arg(1);
                return 1.0f / (1.0f + std::exp(-std::clamp(x * t, -20.0f, 20.0f)));
            }
            if (fn == "rand") {
                float m = (std::max)(1.0f, arg(0));
                return ((float)(std::rand() % 10000) / 10000.0f) * m;
            }
            return 0.0f;
        }
    }
    return 0.0f;
}

float SafeF(const std::string& v, float fallback) { try { return std::stof(v); } catch (...) { return fallback; } }
int SafeI(const std::string& v, int fallback) { try { return std::stoi(v); } catch (...) { return fallback; } }

void ParseSectionLines(const std::vector<std::string>& lines, MilkPreset& outPreset) {
    std::string initAccum, frameAccum;
    std::array<std::string, 4> shapeFrameAccum{};
    std::array<std::string, 4> waveFrameAccum{};

    for (const auto& raw : lines) {
        std::string line = TrimStr(raw);
        if (line.empty() || line[0] == '[' || line[0] == ';') continue;
        if (line.rfind("// @name", 0) == 0) { outPreset.name = TrimStr(line.substr(8)); continue; }
        if (line.rfind("//", 0) == 0) continue;

        size_t eq = line.find('=');
        if (eq == std::string::npos) continue;

        std::string key = TrimStr(line.substr(0, eq));
        std::string val = TrimStr(line.substr(eq + 1));

        if (key.rfind("per_frame_init_", 0) == 0) { initAccum += val + ";"; continue; }
        if (key.rfind("per_frame_", 0) == 0) { frameAccum += val + ";"; continue; }
        if (key.rfind("warp_", 0) == 0 || key.rfind("comp_", 0) == 0) {
            outPreset.hasCustomShaders = true;
            continue;
        }

        // shape_0_per_frame1=...
        if (key.rfind("shape_", 0) == 0 && key.size() > 17 && key[7] == '_') {
            int idx = key[6] - '0';
            if (idx >= 0 && idx < 4 && key.find("per_frame") != std::string::npos) {
                shapeFrameAccum[idx] += val + ";";
                continue;
            }
        }
        // wave_0_per_frame1=...
        if (key.rfind("wave_", 0) == 0 && key.size() > 16 && key[6] == '_') {
            int idx = key[5] - '0';
            if (idx >= 0 && idx < 4 && key.find("per_frame") != std::string::npos) {
                waveFrameAccum[idx] += val + ";";
                continue;
            }
        }

        // Custom shapes shapecode_0_..3_
        if (key.rfind("shapecode_", 0) == 0 && key.size() > 12) {
            int idx = key[10] - '0';
            if (idx >= 0 && idx < 4 && key[11] == '_') {
                std::string prop = key.substr(12);
                auto& sh = outPreset.shapes[idx];
                if (prop == "enabled") sh.enabled = (SafeI(val, 0) != 0);
                else if (prop == "sides") sh.sides = std::clamp(SafeI(val, 4), 3, 32);
                else if (prop == "additive") sh.additive = (SafeI(val, 0) != 0);
                else if (prop == "thickOutline") sh.thickOutline = (SafeI(val, 0) != 0);
                else if (prop == "x") sh.x = SafeF(val, 0.5f);
                else if (prop == "y") sh.y = SafeF(val, 0.5f);
                else if (prop == "rad") sh.rad = SafeF(val, 0.1f);
                else if (prop == "ang") sh.ang = SafeF(val, 0.0f);
                else if (prop == "r") sh.r = SafeF(val, 1.0f);
                else if (prop == "g") sh.g = SafeF(val, 0.0f);
                else if (prop == "b") sh.b = SafeF(val, 0.0f);
                else if (prop == "a") sh.a = SafeF(val, 1.0f);
                else if (prop == "r2") sh.r2 = SafeF(val, 0.0f);
                else if (prop == "g2") sh.g2 = SafeF(val, 1.0f);
                else if (prop == "b2") sh.b2 = SafeF(val, 0.0f);
                else if (prop == "a2") sh.a2 = SafeF(val, 0.0f);
                continue;
            }
        }

        // Custom waves wavecode_0_..3_
        if (key.rfind("wavecode_", 0) == 0 && key.size() > 11) {
            int idx = key[9] - '0';
            if (idx >= 0 && idx < 4 && key[10] == '_') {
                std::string prop = key.substr(11);
                auto& cw = outPreset.customWaves[idx];
                if (prop == "enabled") cw.enabled = (SafeI(val, 0) != 0);
                else if (prop == "bSpectrum") cw.spectrum = (SafeI(val, 0) != 0);
                else if (prop == "bAdditive") cw.additive = (SafeI(val, 0) != 0);
                else if (prop == "scaling") cw.scaling = std::clamp(SafeF(val, 1.0f), 0.1f, 4.0f);
                else if (prop == "r") cw.r = SafeF(val, 0.5f);
                else if (prop == "g") cw.g = SafeF(val, 0.8f);
                else if (prop == "b") cw.b = SafeF(val, 1.0f);
                else if (prop == "a") cw.a = SafeF(val, 0.85f);
                continue;
            }
        }

        // Standard MilkDrop preset keys
        if (key == "fDecay" || key == "decay") outPreset.fDecay = std::clamp(SafeF(val, 0.945f), 0.5f, 0.992f);
        else if (key == "fGammaAdj") outPreset.fGammaAdj = std::clamp(SafeF(val, 1.8f), 0.5f, 4.0f);
        else if (key == "fVideoEchoZoom") outPreset.fVideoEchoZoom = std::clamp(SafeF(val, 1.02f), 0.2f, 4.0f);
        else if (key == "fVideoEchoAlpha") outPreset.fVideoEchoAlpha = std::clamp(SafeF(val, 0.0f), 0.0f, 1.0f);
        else if (key == "nVideoEchoOrientation") outPreset.nVideoEchoOrientation = SafeI(val, 0) & 3;
        else if (key == "nWaveMode") outPreset.nWaveMode = SafeI(val, 0);
        else if (key == "fWaveAlpha") outPreset.fWaveAlpha = std::clamp(SafeF(val, 0.85f), 0.0f, 2.0f);
        else if (key == "fWaveScale") outPreset.fWaveScale = std::clamp(SafeF(val, 1.0f), 0.05f, 5.0f);
        else if (key == "fWaveParam") outPreset.fWaveParam = SafeF(val, 0.0f);
        else if (key == "wave_r") outPreset.waveR = SafeF(val, 0.5f);
        else if (key == "wave_g") outPreset.waveG = SafeF(val, 0.8f);
        else if (key == "wave_b") outPreset.waveB = SafeF(val, 1.0f);
        else if (key == "wave_x") outPreset.waveX = SafeF(val, 0.5f);
        else if (key == "wave_y") outPreset.waveY = SafeF(val, 0.5f);
        else if (key == "zoom") outPreset.zoom = SafeF(val, 1.0f);
        else if (key == "rot") outPreset.rot = SafeF(val, 0.0f);
        else if (key == "cx") outPreset.cx = SafeF(val, 0.5f);
        else if (key == "cy") outPreset.cy = SafeF(val, 0.5f);
        else if (key == "dx") outPreset.dx = SafeF(val, 0.0f);
        else if (key == "dy") outPreset.dy = SafeF(val, 0.0f);
        else if (key == "sx") outPreset.sx = SafeF(val, 1.0f);
        else if (key == "sy") outPreset.sy = SafeF(val, 1.0f);
        else if (key == "warp") outPreset.warp = SafeF(val, 0.08f);
        else if (key == "fWarpAnimSpeed") outPreset.fWarpAnimSpeed = SafeF(val, 1.0f);
        else if (key == "fWarpScale") outPreset.fWarpScale = SafeF(val, 1.33f);
        else if (key == "bDarkenCenter") outPreset.bDarkenCenter = (SafeI(val, 0) != 0);
        else if (key == "bSolarize") outPreset.bSolarize = (SafeI(val, 0) != 0);
        else if (key == "bInvert") outPreset.bInvert = (SafeI(val, 0) != 0);
        else if (key == "bBrighten") outPreset.bBrighten = (SafeI(val, 0) != 0);
        else if (key == "bDarken") outPreset.bDarken = (SafeI(val, 0) != 0);
        else if (key == "ob_size") outPreset.obSize = SafeF(val, 0.01f);
        else if (key == "ob_r") outPreset.obR = SafeF(val, 0.0f);
        else if (key == "ob_g") outPreset.obG = SafeF(val, 0.0f);
        else if (key == "ob_b") outPreset.obB = SafeF(val, 0.0f);
        else if (key == "ob_a") outPreset.obA = SafeF(val, 0.0f);
        else if (key == "ib_size") outPreset.ibSize = SafeF(val, 0.01f);
        else if (key == "ib_r") outPreset.ibR = SafeF(val, 0.25f);
        else if (key == "ib_g") outPreset.ibG = SafeF(val, 0.25f);
        else if (key == "ib_b") outPreset.ibB = SafeF(val, 0.25f);
        else if (key == "ib_a") outPreset.ibA = SafeF(val, 0.0f);
    }

    ParseEquationBlock(initAccum, outPreset.initStmts);
    ParseEquationBlock(frameAccum, outPreset.perFrameStmts);
    for (int i = 0; i < 4; ++i) {
        ParseEquationBlock(shapeFrameAccum[i], outPreset.shapes[i].perFrameStmts);
        ParseEquationBlock(waveFrameAccum[i], outPreset.customWaves[i].perFrameStmts);
    }
}

void InitPresetMetadata(const std::wstring& path, MilkPreset& p) {
    p = MilkPreset{};
    p.path = path;
    size_t slash = path.find_last_of(L"\\/");
    std::wstring wfn = (slash != std::wstring::npos) ? path.substr(slash + 1) : path;
    p.filename = WideToUtf8(wfn);
    std::string disp = p.filename;
    size_t dot = disp.rfind('.');
    if (dot != std::string::npos) disp = disp.substr(0, dot);
    for (char& c : disp) if (c == '_') c = ' ';
    p.name = disp;

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
        p.lastWriteTime = fad.ftLastWriteTime;
    }
}

} // namespace

bool MilkEngine::LoadPresetFile(const std::wstring& path, MilkPreset& outPreset, std::string& outErr) {
    std::ifstream in(path);
    if (!in) { outErr = "Could not open .milk file"; return false; }

    InitPresetMetadata(path, outPreset);
    std::vector<std::string> lines;
    std::string line;
    while (std::getline(in, line)) lines.push_back(std::move(line));

    ParseSectionLines(lines, outPreset);
    ResetPresetState(outPreset);
    return true;
}

bool MilkEngine::LoadMilk2File(const std::wstring& path, MilkPreset& outA, MilkPreset& outB,
                               BlendMode& outBlend, std::string& outErr) {
    std::ifstream in(path);
    if (!in) { outErr = "Could not open .milk2 file"; return false; }

    InitPresetMetadata(path, outA);
    InitPresetMetadata(path, outB);
    outBlend = BlendMode::Screen;

    std::vector<std::string> linesA, linesB;
    int curSection = 0; // 0 = header/A, 1 = B
    std::string line;
    while (std::getline(in, line)) {
        std::string t = TrimStr(line);
        if (t == "[preset01]" || t == "[PRESET01]") { curSection = 1; continue; }
        if (t == "[preset00]" || t == "[PRESET00]") { curSection = 0; continue; }
        if (t.rfind("blend_pattern=", 0) == 0 || t.rfind("nMixType=", 0) == 0) {
            int bp = SafeI(t.substr(t.find('=') + 1), 0);
            outBlend = static_cast<BlendMode>(std::abs(bp) % (int)BlendMode::Count);
        }
        if (curSection == 0) linesA.push_back(std::move(line));
        else linesB.push_back(std::move(line));
    }

    ParseSectionLines(linesA, outA);
    if (!linesB.empty()) ParseSectionLines(linesB, outB);
    else ParseSectionLines(linesA, outB);
    ResetPresetState(outA);
    ResetPresetState(outB);
    return true;
}

void MilkEngine::ResetPresetState(MilkPreset& preset) {
    preset.vars.clear();
    preset.initialized = false;
}

void MilkEngine::EvaluateFrame(MilkPreset& preset, float time, float fps, float frame,
                               float trailCalmness, const AudioSnapshot& audio, MilkGpuParams& outGpu) {
    auto& v = preset.vars;

    // Seed authentic MilkDrop audio inputs (1.0 = steady groove, 1.8..2.8 = big bass hits!)
    float mBass = audio.hasSignal ? (0.35f + audio.bass * 1.25f) : (0.45f + 0.15f * std::sin(time * 0.8f));
    float mMid  = audio.hasSignal ? (0.35f + audio.mid  * 1.20f) : (0.45f + 0.12f * std::cos(time * 0.6f));
    float mTreb = audio.hasSignal ? (0.30f + audio.treb * 1.20f) : (0.40f + 0.10f * std::sin(time * 1.1f));

    v["time"] = time;
    v["fps"] = (std::max)(15.0f, fps);
    v["frame"] = frame;
    v["progress"] = std::fmod(time / 30.0f, 1.0f);
    v["bass"] = mBass;
    v["mid"] = mMid;
    v["treb"] = mTreb;
    v["bass_att"] = audio.bassAtt;
    v["mid_att"] = audio.midAtt;
    v["treb_att"] = audio.trebAtt;
    v["vol"] = audio.vol;
    v["beat"] = audio.beat;
    v["pi"] = kPi;

    // Reset preset frame defaults
    v["zoom"] = preset.zoom;
    v["rot"] = preset.rot;
    v["cx"] = preset.cx;
    v["cy"] = preset.cy;
    v["dx"] = preset.dx;
    v["dy"] = preset.dy;
    v["sx"] = preset.sx;
    v["sy"] = preset.sy;
    v["warp"] = preset.warp;
    v["decay"] = preset.fDecay;
    v["wave_r"] = preset.waveR;
    v["wave_g"] = preset.waveG;
    v["wave_b"] = preset.waveB;
    v["wave_a"] = preset.fWaveAlpha;
    v["wave_x"] = preset.waveX;
    v["wave_y"] = preset.waveY;
    v["wave_mystery"] = preset.fWaveParam;
    v["wave_mode"] = (float)preset.nWaveMode;
    v["ob_size"] = preset.obSize;
    v["ob_r"] = preset.obR; v["ob_g"] = preset.obG; v["ob_b"] = preset.obB; v["ob_a"] = preset.obA;
    v["ib_size"] = preset.ibSize;
    v["ib_r"] = preset.ibR; v["ib_g"] = preset.ibG; v["ib_b"] = preset.ibB; v["ib_a"] = preset.ibA;
    v["echo_zoom"] = preset.fVideoEchoZoom;
    v["echo_alpha"] = preset.fVideoEchoAlpha;
    v["echo_orient"] = (float)preset.nVideoEchoOrientation;

    if (!preset.initialized) {
        for (const auto& st : preset.initStmts) {
            float res = EvalNode(st.expr.get(), v);
            if (std::isfinite(res)) v[st.targetVar] = res;
        }
        preset.initialized = true;
    }

    for (const auto& st : preset.perFrameStmts) {
        float res = EvalNode(st.expr.get(), v);
        if (std::isfinite(res)) v[st.targetVar] = res;
    }

    // Check if preset actually has visible audio emitters (main wave, custom waves, or custom shapes)
    int activeCustomWaves = 0;
    for (int i = 0; i < 4; ++i) {
        const auto& cw = preset.customWaves[i];
        if (cw.enabled && cw.a > 0.01f) ++activeCustomWaves;
    }
    int activeShapes = 0;
    for (int i = 0; i < 4; ++i) {
        if (preset.shapes[i].enabled && preset.shapes[i].a > 0.01f) ++activeShapes;
    }

    // Music-Reactivity Guarantee: many MilkDrop 2/3 presets set fWaveAlpha=0 and relied on DX9 HLSL comp_ shaders.
    // Synthesize a clean, tasteful music-driven wave & subtle bass zoom so NO preset ever sits dead or ignores music!
    float finalWaveA = v["wave_a"];
    float finalZoom = v["zoom"];
    float finalRot = v["rot"];
    if (finalWaveA < 0.08f && activeCustomWaves == 0) {
        finalWaveA = 0.72f + audio.beat * 0.35f;
        // Derive clean musical colors if preset left wave colors near black
        if (v["wave_r"] + v["wave_g"] + v["wave_b"] < 0.25f) {
            v["wave_r"] = 0.45f + 0.45f * std::sin(time * 0.45f + audio.bass);
            v["wave_g"] = 0.55f + 0.40f * std::sin(time * 0.37f + 2.1f);
            v["wave_b"] = 0.75f + 0.25f * std::cos(time * 0.51f + 4.2f);
        }
    }
    // Add subtle unmistakable bass breathing when a preset's equations left zoom completely static
    if (std::fabs(finalZoom - 1.0f) < 0.004f) {
        finalZoom = 1.012f + audio.bass * 0.028f + audio.beat * 0.022f;
    } else if (audio.hasSignal) {
        finalZoom += audio.beat * 0.014f;
    }
    if (std::fabs(finalRot) < 0.001f && audio.hasSignal) {
        finalRot = 0.010f * std::sin(time * 0.45f) * (0.4f + audio.mid);
    }

    // Apply user Trail Calmness control (keeps visuals clean & uncluttered instead of noisy soup)
    float calmFactor = std::clamp(trailCalmness, 0.60f, 1.0f);
    float tunedDecay = std::clamp(v["decay"], 0.72f, 0.965f) * (0.83f + 0.17f * calmFactor);

    outGpu.motion[0] = std::clamp(finalZoom, 0.72f, 1.38f);
    outGpu.motion[1] = std::clamp(finalRot, -0.45f, 0.45f);
    outGpu.motion[2] = std::clamp(v["dx"], -0.18f, 0.18f);
    outGpu.motion[3] = std::clamp(v["dy"], -0.18f, 0.18f);

    outGpu.center[0] = std::clamp(v["cx"], 0.1f, 0.9f);
    outGpu.center[1] = std::clamp(v["cy"], 0.1f, 0.9f);
    outGpu.center[2] = std::clamp(v["sx"], 0.65f, 1.55f);
    outGpu.center[3] = std::clamp(v["sy"], 0.65f, 1.55f);

    outGpu.warp[0] = std::clamp(v["warp"], 0.0f, 1.8f);
    outGpu.warp[1] = std::clamp(preset.fWarpAnimSpeed, 0.1f, 4.0f);
    outGpu.warp[2] = std::clamp(preset.fWarpScale, 0.25f, 5.0f);
    outGpu.warp[3] = std::clamp(tunedDecay, 0.68f, 0.955f);

    outGpu.echo[0] = std::clamp(v["echo_zoom"], 0.55f, 2.2f);
    outGpu.echo[1] = std::clamp(v["echo_alpha"], 0.0f, 0.62f);
    outGpu.echo[2] = std::fmod(std::fabs(v["echo_orient"]), 4.0f);
    outGpu.echo[3] = std::clamp(preset.fGammaAdj, 0.75f, 2.2f);

    outGpu.waveCol[0] = std::clamp(v["wave_r"], 0.0f, 1.4f);
    outGpu.waveCol[1] = std::clamp(v["wave_g"], 0.0f, 1.4f);
    outGpu.waveCol[2] = std::clamp(v["wave_b"], 0.0f, 1.4f);
    outGpu.waveCol[3] = std::clamp(finalWaveA, 0.0f, 1.35f);

    outGpu.waveCfg[0] = std::fmod(std::fabs(v["wave_mode"]), 8.0f);
    outGpu.waveCfg[1] = std::clamp(preset.fWaveScale, 0.2f, 3.0f);
    outGpu.waveCfg[2] = std::clamp(v["wave_x"], 0.1f, 0.9f);
    outGpu.waveCfg[3] = std::clamp(v["wave_y"], 0.1f, 0.9f);

    outGpu.flags[0] = std::clamp(v["wave_mystery"], -1.0f, 1.0f);
    outGpu.flags[1] = preset.bDarkenCenter ? 1.0f : 0.0f;
    outGpu.flags[2] = preset.bSolarize ? 1.0f : 0.0f;
    outGpu.flags[3] = preset.bInvert ? 1.0f : 0.0f;

    outGpu.borderO[0] = std::clamp(v["ob_r"], 0.0f, 1.0f);
    outGpu.borderO[1] = std::clamp(v["ob_g"], 0.0f, 1.0f);
    outGpu.borderO[2] = std::clamp(v["ob_b"], 0.0f, 1.0f);
    outGpu.borderO[3] = std::clamp(v["ob_size"] * v["ob_a"], 0.0f, 0.16f);

    outGpu.borderI[0] = std::clamp(v["ib_r"], 0.0f, 1.0f);
    outGpu.borderI[1] = std::clamp(v["ib_g"], 0.0f, 1.0f);
    outGpu.borderI[2] = std::clamp(v["ib_b"], 0.0f, 1.0f);
    outGpu.borderI[3] = std::clamp(v["ib_size"] * v["ib_a"], 0.0f, 0.16f);

    // Evaluate Custom Shapes (+ their shape_N_per_frame equations!)
    for (int i = 0; i < 4; ++i) {
        const auto& sh = preset.shapes[i];
        if (sh.enabled) {
            std::unordered_map<std::string, float> sv = v;
            sv["x"] = sh.x; sv["y"] = sh.y; sv["rad"] = sh.rad; sv["ang"] = sh.ang;
            sv["r"] = sh.r; sv["g"] = sh.g; sv["b"] = sh.b; sv["a"] = sh.a;
            sv["r2"] = sh.r2; sv["g2"] = sh.g2; sv["b2"] = sh.b2; sv["a2"] = sh.a2;
            sv["sides"] = (float)sh.sides;
            for (const auto& st : sh.perFrameStmts) {
                float res = EvalNode(st.expr.get(), sv);
                if (std::isfinite(res)) sv[st.targetVar] = res;
            }
            float a = std::clamp(sv["a"], 0.0f, 1.0f);
            float rad = std::clamp(sv["rad"], 0.0f, 0.85f) * (1.0f + audio.bass * 0.24f + audio.beat * 0.18f);
            if (a > 0.01f && rad > 0.005f) {
                outGpu.shapePos[i][0] = std::clamp(sv["x"], 0.05f, 0.95f);
                outGpu.shapePos[i][1] = std::clamp(sv["y"], 0.05f, 0.95f);
                outGpu.shapePos[i][2] = rad;
                outGpu.shapePos[i][3] = sv["ang"] + time * (0.3f + i * 0.15f);
                outGpu.shapeCol[i][0] = std::clamp(sv["r"], 0.0f, 1.2f);
                outGpu.shapeCol[i][1] = std::clamp(sv["g"], 0.0f, 1.2f);
                outGpu.shapeCol[i][2] = std::clamp(sv["b"], 0.0f, 1.2f);
                outGpu.shapeCol[i][3] = a * 0.8f;
                outGpu.shapeCol2[i][0] = std::clamp(sv["r2"], 0.0f, 1.2f);
                outGpu.shapeCol2[i][1] = std::clamp(sv["g2"], 0.0f, 1.2f);
                outGpu.shapeCol2[i][2] = std::clamp(sv["b2"], 0.0f, 1.2f);
                outGpu.shapeCol2[i][3] = std::clamp(sv["sides"], 3.0f, 32.0f);
                continue;
            }
        }
        outGpu.shapePos[i][2] = 0.0f;
        outGpu.shapeCol[i][3] = 0.0f;
    }

    // Evaluate Custom Waves (wavecode_0..3 + wave_N_per_frame equations!)
    for (int i = 0; i < 4; ++i) {
        const auto& cw = preset.customWaves[i];
        if (cw.enabled) {
            std::unordered_map<std::string, float> wv = v;
            wv["r"] = cw.r; wv["g"] = cw.g; wv["b"] = cw.b; wv["a"] = cw.a;
            wv["scaling"] = cw.scaling;
            for (const auto& st : cw.perFrameStmts) {
                float res = EvalNode(st.expr.get(), wv);
                if (std::isfinite(res)) wv[st.targetVar] = res;
            }
            float a = std::clamp(wv["a"], 0.0f, 1.1f);
            if (a > 0.01f) {
                outGpu.cWaveCol[i][0] = std::clamp(wv["r"], 0.0f, 1.3f);
                outGpu.cWaveCol[i][1] = std::clamp(wv["g"], 0.0f, 1.3f);
                outGpu.cWaveCol[i][2] = std::clamp(wv["b"], 0.0f, 1.3f);
                outGpu.cWaveCol[i][3] = a * 0.72f;
                outGpu.cWaveCfg[i][0] = cw.spectrum ? 1.0f : 0.0f;
                outGpu.cWaveCfg[i][1] = std::clamp(wv["scaling"], 0.25f, 2.5f);
                outGpu.cWaveCfg[i][2] = (float)i * 0.25f;
                outGpu.cWaveCfg[i][3] = ((float)i - 1.5f) * 0.14f;
                continue;
            }
        }
        outGpu.cWaveCol[i][3] = 0.0f;
    }

    (void)activeShapes;
}

} // namespace flux
