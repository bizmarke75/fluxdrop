#include "shadertoy_compat.h"

#include <fstream>
#include <sstream>
#include <regex>
#include <cctype>

namespace flux {

namespace {

std::string TrimST(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

// Replace single-argument vec2(expr), vec3(expr), vec4(expr) with _v2(expr), _v3(expr), _v4(expr)
// while leaving multi-argument vec3(a, b, c) intact.
std::string FixSingleArgVecCtors(const std::string& code, const std::string& vecName, const std::string& helperName) {
    std::string out;
    out.reserve(code.size() + 128);
    size_t i = 0;
    const size_t n = code.size();
    const size_t vn = vecName.size();

    while (i < n) {
        bool match = false;
        if (i + vn < n && code.compare(i, vn, vecName) == 0) {
            bool prevOk = (i == 0 || (!std::isalnum((unsigned char)code[i - 1]) && code[i - 1] != '_'));
            size_t p = i + vn;
            while (p < n && std::isspace((unsigned char)code[p])) ++p;
            if (prevOk && p < n && code[p] == '(') {
                // Scan balanced parentheses to see if there is any top-level comma
                int depth = 1;
                bool hasComma = false;
                size_t j = p + 1;
                while (j < n && depth > 0) {
                    if (code[j] == '(') ++depth;
                    else if (code[j] == ')') --depth;
                    else if (code[j] == ',' && depth == 1) hasComma = true;
                    ++j;
                }
                if (depth == 0 && !hasComma) {
                    out += helperName;
                    out += "(";
                    // Recursively process inner argument
                    std::string inner = code.substr(p + 1, j - p - 2);
                    out += FixSingleArgVecCtors(inner, vecName, helperName);
                    out += ")";
                    i = j;
                    match = true;
                }
            }
        }
        if (!match) {
            out.push_back(code[i]);
            ++i;
        }
    }
    return out;
}

} // namespace

bool ShadertoyCompat::TranspileFileToHlsl(const std::wstring& path, std::string& outHlsl, SceneMeta& outMeta, std::string& outErr) {
    std::ifstream in(path);
    if (!in) {
        outErr = "Could not open Shadertoy file";
        return false;
    }

    outMeta.path = path;
    size_t slash = path.find_last_of(L"\\/");
    std::wstring wfn = (slash != std::wstring::npos) ? path.substr(slash + 1) : path;
    outMeta.filename = WideToUtf8(wfn);
    outMeta.category = "SHADERTOY";
    outMeta.defaultDecay = 0.85f;

    // Default display name from filename without extension
    std::string disp = outMeta.filename;
    size_t dot = disp.rfind('.');
    if (dot != std::string::npos) disp = disp.substr(0, dot);
    for (char& c : disp) if (c == '_') c = ' ';
    outMeta.name = disp;

    WIN32_FILE_ATTRIBUTE_DATA fad{};
    if (GetFileAttributesExW(path.c_str(), GetFileExInfoStandard, &fad)) {
        outMeta.lastWriteTime = fad.ftLastWriteTime;
    }

    std::ostringstream rawBuf;
    std::string line;
    int lineNo = 0;
    while (std::getline(in, line)) {
        ++lineNo;
        std::string trimmed = TrimST(line);
        if (lineNo <= 16) {
            if (trimmed.rfind("// @name", 0) == 0) outMeta.name = TrimST(trimmed.substr(8));
            else if (trimmed.rfind("// @category", 0) == 0) outMeta.category = TrimST(trimmed.substr(12));
            else if (trimmed.rfind("// @accent", 0) == 0) outMeta.accent = TrimST(trimmed.substr(10));
        }
        // Strip GLSL-only directives
        if (trimmed.rfind("#version", 0) == 0) continue;
        if (trimmed.rfind("precision ", 0) == 0) continue;
        rawBuf << line << "\n";
    }

    std::string body = rawBuf.str();

    // Standard GLSL -> HLSL token conversions
    body = std::regex_replace(body, std::regex(R"(\btexture2D\s*\()"), "stSample(");
    body = std::regex_replace(body, std::regex(R"(\btexture\s*\()"), "stSample(");
    body = std::regex_replace(body, std::regex(R"(\btexelFetch\s*\()"), "stTexelFetch(");
    body = std::regex_replace(body, std::regex(R"(\batan\s*\()"), "stAtan(");
    body = std::regex_replace(body, std::regex(R"(\bdFdx\s*\()"), "ddx(");
    body = std::regex_replace(body, std::regex(R"(\bdFdy\s*\()"), "ddy(");

    // Escape common GLSL variable names that are reserved keywords in HLSL
    body = std::regex_replace(body, std::regex(R"(\bline\b)"), "_st_line");
    body = std::regex_replace(body, std::regex(R"(\bpoint\b)"), "_st_point");
    body = std::regex_replace(body, std::regex(R"(\bsample\b)"), "_st_sample");
    body = std::regex_replace(body, std::regex(R"(\blinear\b)"), "_st_linear");

    // Fix single-scalar GLSL vec constructors: vec3(0.0) -> _v3(0.0)
    body = FixSingleArgVecCtors(body, "vec2", "_v2");
    body = FixSingleArgVecCtors(body, "vec3", "_v3");
    body = FixSingleArgVecCtors(body, "vec4", "_v4");

    // Wrap with FluxDrop Shadertoy compatibility header + DX11 PS entry point
    std::ostringstream hlsl;
    hlsl << "#include \"_shadertoy.hlsli\"\n\n"
         << body << "\n\n"
         << "float4 main(PSInput _in) : SV_TARGET {\n"
         << "    float4 _fragColor = float4(0.0, 0.0, 0.0, 1.0);\n"
         << "    float2 _fragCoord = float2(_in.uv.x * uRes.x, (1.0 - _in.uv.y) * uRes.y);\n"
         << "    mainImage(_fragColor, _fragCoord);\n"
         << "    return float4(min(max(_fragColor.rgb, 0.0), 4.0), 1.0);\n"
         << "}\n";

    outHlsl = hlsl.str();
    return true;
}

} // namespace flux
