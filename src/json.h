// Fleet Board: a small JSON value, parser and writer (no dependencies, enough for the board's API and plan files).
#pragma once
#include <string>
#include <vector>
#include <map>
#include <memory>
namespace fb {
struct Json {
    enum T { NUL, BOOL, NUM, STR, ARR, OBJ, RAW } t = NUL;   // RAW: s is JSON text already, written out as it is (Board::State's big unchanging parts)
    bool b = false; double n = 0; std::string s;
    std::vector<Json> a; std::vector<std::pair<std::string, Json>> o;   // object keeps its order
    Json() = default;
    Json(bool v) : t(BOOL), b(v) {}
    Json(int v) : t(NUM), n(v) {}
    Json(double v) : t(NUM), n(v) {}
    Json(const char* v) : t(STR), s(v) {}
    Json(const std::string& v) : t(STR), s(v) {}
    static Json Arr() { Json j; j.t = ARR; return j; }
    static Json Obj() { Json j; j.t = OBJ; return j; }
    static Json Raw(std::string text) { Json j; j.t = RAW; j.s = std::move(text); return j; }
    // reading (missing keys give a shared null)
    const Json& operator[](const char* k) const;
    const Json& operator[](size_t i) const;
    bool Has(const char* k) const;
    double Num(double def = 0) const { return t == NUM ? n : t == BOOL ? (b ? 1 : 0) : def; }
    bool Bool(bool def = false) const { return t == BOOL ? b : t == NUM ? n != 0 : def; }
    std::string Str(const std::string& def = "") const { return t == STR ? s : def; }
    size_t Size() const { return t == ARR ? a.size() : t == OBJ ? o.size() : 0; }
    // writing
    Json& Set(const std::string& k, Json v);
    Json& Add(std::string k, Json v) { if (t != OBJ) { t = OBJ; o.clear(); } o.emplace_back(std::move(k), std::move(v)); return o.back().second; }
    Json& Push(Json v) { if (t != ARR) { t = ARR; a.clear(); } a.push_back(std::move(v)); return a.back(); }
    std::string Dump() const { std::string out; out.reserve(256); DumpTo(out); return out; }
    void DumpTo(std::string& out) const;
    static void AppendEscaped(const std::string& s, std::string& out);
    static void AppendNum(double n, std::string& out);
    static bool Parse(const std::string& text, Json& out, std::string* err = nullptr);
};
}  // namespace fb
