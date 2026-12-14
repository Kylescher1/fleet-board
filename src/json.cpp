#include "json.h"
#include <charconv>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
namespace fb {
static const Json kNull;
const Json& Json::operator[](const char* k) const {
    if (t == OBJ) for (auto& kv : o) if (kv.first == k) return kv.second;
    return kNull;
}
const Json& Json::operator[](size_t i) const { return t == ARR && i < a.size() ? a[i] : kNull; }
bool Json::Has(const char* k) const { if (t == OBJ) for (auto& kv : o) if (kv.first == k) return true; return false; }
Json& Json::Set(const std::string& k, Json v) {
    if (t != OBJ) { t = OBJ; o.clear(); }
    for (auto& kv : o) if (kv.first == k) { kv.second = std::move(v); return kv.second; }
    o.emplace_back(k, std::move(v)); return o.back().second;
}
static void Esc(const std::string& s, std::string& out) {
    out += '"';
    for (unsigned char c : s) {
        switch (c) {
        case '"': out += "\\\""; break; case '\\': out += "\\\\"; break;
        case '\n': out += "\\n"; break; case '\r': out += "\\r"; break; case '\t': out += "\\t"; break;
        default: if (c < 0x20) { char b[8]; snprintf(b, sizeof b, "\\u%04x", c); out += b; } else out += (char)c;
        }
    }
    out += '"';
}
void Json::AppendEscaped(const std::string& s, std::string& out) { Esc(s, out); }
// Locale-independent number formatting (up to 4 decimal places for normal magnitudes, scientific for huge ones)
void Json::AppendNum(double n, std::string& out) {
    if (!std::isfinite(n)) { out += "null"; return; }
    if (std::fabs(n) < 1e14) {
        int64_t scaled = (int64_t)std::llround(n * 10000.0);
        if (scaled == 0) { out += '0'; return; }
        if (scaled < 0) { out += '-'; scaled = -scaled; }
        int64_t ip = scaled / 10000, fp = scaled % 10000;
        char b[32];
        auto res = std::to_chars(b, b + sizeof b, ip);
        out.append(b, (size_t)(res.ptr - b));
        if (fp != 0) {
            char f[5] = {'.', (char)('0' + fp / 1000), (char)('0' + (fp / 100) % 10), (char)('0' + (fp / 10) % 10), (char)('0' + fp % 10)};
            int len = 5;
            while (len > 2 && f[len - 1] == '0') len--;
            out.append(f, (size_t)len);
        }
        return;
    }
    char b[48];
    int k = snprintf(b, sizeof b, "%.15g", n);
    if (k <= 0 || k >= (int)sizeof b) { out += "null"; return; }
    for (int i = 0; i < k; i++) if (b[i] == ',') b[i] = '.';   // guard against non-C locale decimal comma
    out.append(b, (size_t)k);
}
void Json::DumpTo(std::string& out) const {
    switch (t) {
    case NUL: out += "null"; break;
    case BOOL: out += b ? "true" : "false"; break;
    case NUM: AppendNum(n, out); break;
    case STR: Esc(s, out); break;
    case ARR: out += '['; for (size_t i = 0; i < a.size(); i++) { if (i) out += ','; a[i].DumpTo(out); } out += ']'; break;
    case OBJ: out += '{'; for (size_t i = 0; i < o.size(); i++) { if (i) out += ','; Esc(o[i].first, out); out += ':'; o[i].second.DumpTo(out); } out += '}'; break;
    }
}
namespace {
struct P {
    const char* p; const char* e; std::string err; int depth = 0;
    void Ws() { while (p < e && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
    bool Fail(const char* m) { if (err.empty()) err = m; return false; }
    bool Lit(const char* w) { size_t l = strlen(w); if ((size_t)(e - p) < l || memcmp(p, w, l)) return false; p += l; return true; }
    static void Utf8(unsigned c, std::string& s) {
        if (c < 0x80) s += (char)c;
        else if (c < 0x800) { s += (char)(0xC0 | c >> 6); s += (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { s += (char)(0xE0 | c >> 12); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
        else { s += (char)(0xF0 | c >> 18); s += (char)(0x80 | (c >> 12 & 63)); s += (char)(0x80 | (c >> 6 & 63)); s += (char)(0x80 | (c & 63)); }
    }
    bool Hex4(unsigned& v) { if (e - p < 4) return false; v = 0; for (int i = 0; i < 4; i++) { char c = *p++; v <<= 4; if (c >= '0' && c <= '9') v |= c - '0'; else if (c >= 'a' && c <= 'f') v |= c - 'a' + 10; else if (c >= 'A' && c <= 'F') v |= c - 'A' + 10; else return false; } return true; }
    bool Str(std::string& s) {
        p++;
        while (p < e && *p != '"') {
            if (*p == '\\') {
                if (++p >= e) return Fail("bad escape");
                char c = *p++;
                switch (c) {
                case 'n': s += '\n'; break; case 't': s += '\t'; break; case 'r': s += '\r'; break; case 'b': s += '\b'; break; case 'f': s += '\f'; break;
                case 'u': { unsigned v; if (!Hex4(v)) return Fail("bad \\u");
                    if (v >= 0xD800 && v < 0xDC00 && e - p >= 6 && p[0] == '\\' && p[1] == 'u') {
                        p += 2; unsigned w; if (!Hex4(w) || w < 0xDC00 || w > 0xDFFF) return Fail("bad \\u");
                        v = 0x10000 + ((v - 0xD800) << 10) + (w - 0xDC00);
                    }
                    Utf8(v, s); break; }
                default: s += c;
                }
            } else s += *p++;
        }
        if (p >= e) return Fail("unterminated string");
        p++; return true;
    }
    bool Val(Json& j) {
        if (++depth > 64) return Fail("too deep");
        Ws(); if (p >= e) return Fail("unexpected end");
        bool ok = true;
        if (*p == '{') {
            j = Json::Obj(); p++; Ws();
            if (p < e && *p == '}') p++;
            else for (;;) {
                Ws(); if (p >= e || *p != '"') { ok = Fail("expected a key"); break; }
                std::string k; if (!Str(k)) { ok = false; break; }
                Ws(); if (p >= e || *p != ':') { ok = Fail("expected :"); break; } p++;
                Json v; if (!Val(v)) { ok = false; break; } j.o.emplace_back(std::move(k), std::move(v));
                Ws(); if (p < e && *p == ',') { p++; continue; } if (p < e && *p == '}') { p++; break; } ok = Fail("expected , or }"); break;
            }
        } else if (*p == '[') {
            j = Json::Arr(); p++; Ws();
            if (p < e && *p == ']') p++;
            else for (;;) {
                Json v; if (!Val(v)) { ok = false; break; } j.a.push_back(std::move(v));
                Ws(); if (p < e && *p == ',') { p++; continue; } if (p < e && *p == ']') { p++; break; } ok = Fail("expected , or ]"); break;
            }
        } else if (*p == '"') { j = Json(""); ok = Str(j.s); }
        else if (Lit("true")) j = Json(true);
        else if (Lit("false")) j = Json(false);
        else if (Lit("null")) j = Json();
        else {
            // Strict RFC 8259 JSON number parsing, locale-independent
            const char* q = p;
            bool neg = false;
            if (q < e && *q == '-') { neg = true; q++; }
            if (q >= e || *q < '0' || *q > '9') { ok = Fail("unexpected character"); }
            else {
                const char* intStart = q;
                if (*q == '0') q++;
                else while (q < e && *q >= '0' && *q <= '9') q++;
                bool fracOk = true;
                if (q < e && *q == '.') {
                    q++;
                    if (q >= e || *q < '0' || *q > '9') fracOk = false;
                    else while (q < e && *q >= '0' && *q <= '9') q++;
                }
                if (fracOk && q < e && (*q == 'e' || *q == 'E')) {
                    q++;
                    if (q < e && (*q == '+' || *q == '-')) q++;
                    if (q >= e || *q < '0' || *q > '9') fracOk = false;
                    else while (q < e && *q >= '0' && *q <= '9') q++;
                }
                if (!fracOk) { ok = Fail("bad number"); }
                else {
                    // Locale-independent double conversion: parse mantissa & decimal exponent directly
                    double v = 0;
                    const char* d = intStart;
                    int sig = 0, exp10 = 0;
                    while (d < q && *d >= '0' && *d <= '9') {
                        if (sig < 18) { v = v * 10.0 + (*d - '0'); if (v != 0) sig++; }
                        else exp10++;
                        d++;
                    }
                    if (d < q && *d == '.') {
                        d++;
                        while (d < q && *d >= '0' && *d <= '9') {
                            if (sig < 18) { v = v * 10.0 + (*d - '0'); exp10--; if (v != 0) sig++; }
                            d++;
                        }
                    }
                    if (d < q && (*d == 'e' || *d == 'E')) {
                        d++; int esign = 1, ev = 0;
                        if (d < q && (*d == '+' || *d == '-')) { if (*d == '-') esign = -1; d++; }
                        while (d < q && *d >= '0' && *d <= '9') { if (ev < 10000) ev = ev * 10 + (*d - '0'); d++; }
                        exp10 += esign * ev;
                    }
                    if (exp10 != 0) v *= std::pow(10.0, exp10);
                    if (neg) v = -v;
                    if (!std::isfinite(v)) { ok = Fail("number out of range"); }
                    else { p = q; j = Json(v); }
                }
            }
        }
        depth--; return ok;
    }
};
}  // namespace
bool Json::Parse(const std::string& text, Json& out, std::string* err) {
    P ps{text.data(), text.data() + text.size()};
    bool ok = ps.Val(out); ps.Ws();
    if (ok && ps.p != ps.e) ok = ps.Fail("text after the value");
    if (!ok && err) *err = ps.err;
    return ok;
}
}  // namespace fb
