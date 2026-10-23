// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// mcp_json.h — легковесный JSON для MCP JSON-RPC 2.0. Ноль зависимостей.
#pragma once

#include <cstdint>
#include <cstring>
#include <cstdlib>
#include <cstdio>
#include <vector>
#include <string>
#include <utility>

namespace mcp {

struct Json {
    enum Type : uint8_t { Null, Bool, Number, String, Array, Object } tag = Null;

    // ── Хранилище (union для компактности) ─────────────────────────
    bool   bval = false;
    double nval = 0.0;
    char   sso[48] = {};               // короткие строки без аллокации
    std::string*     hstr = nullptr;    // длинные строки
    std::vector<Json>* arr = nullptr;   // Array
    std::vector<std::pair<std::string,Json>>* obj = nullptr; // Object

    // ── Конструкторы ───────────────────────────────────────────────
    Json() = default;
    Json(std::nullptr_t) : tag(Null) {}
    Json(bool b)          : tag(Bool),   bval(b) {}
    Json(int v)           : tag(Number), nval((double)v) {}
    Json(double v)        : tag(Number), nval(v) {}
    Json(const char* s)   : tag(String)  { str_set(s, strlen(s)); }
    Json(const std::string& s) : tag(String) { str_set(s.c_str(), s.size()); }

    ~Json() { clear(); }

    Json(Json&& other) noexcept { move_from(std::move(other)); }
    Json& operator=(Json&& other) noexcept {
        if (this != &other) { clear(); move_from(std::move(other)); }
        return *this;
    }

    // Копирование — нужно для std::vector<Json>
    Json(const Json& other) { copy_from(other); }
    Json& operator=(const Json& other) {
        if (this != &other) { clear(); copy_from(other); }
        return *this;
    }

    // ═══ Аксессоры ════════════════════════════════════════════════════

    Type jtype() const { return tag; }
    bool is_null()   const { return tag == Null; }
    bool is_bool()   const { return tag == Bool; }
    bool is_number() const { return tag == Number; }
    bool is_string() const { return tag == String; }
    bool is_array()  const { return tag == Array; }
    bool is_object() const { return tag == Object; }

    bool   as_bool()   const { return bval; }
    double as_number() const { return nval; }
    int    as_int()    const { return (int)nval; }

    const char* as_string() const { return hstr ? hstr->c_str() : sso; }

    const std::vector<Json>& as_array() const { return *arr; }
    size_t arr_size() const { return arr ? arr->size() : 0; }
    Json& operator[](size_t i) { return (*arr)[i]; }
    const Json& operator[](size_t i) const { return (*arr)[i]; }

    size_t obj_size() const { return obj ? obj->size() : 0; }
    Json* find(const char* key) {
        if (!obj) return nullptr;
        for (auto& kv : *obj) if (kv.first == key) return &kv.second;
        return nullptr;
    }
    const Json* find(const char* key) const {
        if (!obj) return nullptr;
        for (auto& kv : *obj) if (kv.first == key) return &kv.second;
        return nullptr;
    }
    const char* get_string(const char* key, const char* def = "") const {
        auto* j = find(key);
        return (j && j->is_string()) ? j->as_string() : def;
    }
    double get_number(const char* key, double def = 0.0) const {
        auto* j = find(key);
        return (j && j->is_number()) ? j->as_number() : def;
    }
    bool get_bool(const char* key, bool def = false) const {
        auto* j = find(key);
        return (j && j->is_bool()) ? j->as_bool() : def;
    }

    // ═══ Сборка ═══════════════════════════════════════════════════════

    void push_back(Json item) {
        if (tag != Array) { clear(); tag = Array; arr = new std::vector<Json>(); }
        arr->push_back(std::move(item));
    }
    void set(const char* key, Json value) {
        if (tag != Object) { clear(); tag = Object; obj = new std::vector<std::pair<std::string,Json>>(); }
        for (auto& kv : *obj) {
            if (kv.first == key) { kv.second = std::move(value); return; }
        }
        obj->emplace_back(key, std::move(value));
    }

    // ═══ Парсинг ══════════════════════════════════════════════════════

    static Json parse(const char* s) {
        const char* p = s;
        skip_ws(p);
        return parse_value(p);
    }

    // ═══ Сериализация ═════════════════════════════════════════════════

    std::string to_string() const {
        std::string out;
        out.reserve(256);
        stringify(*this, out);
        return out;
    }

private:
    void clear() {
        switch (tag) {
            case String: delete hstr; hstr = nullptr; sso[0] = '\0'; break;
            case Array:  delete arr; arr = nullptr; break;
            case Object: delete obj; obj = nullptr; break;
            default: break;
        }
        tag = Null;
    }

    void move_from(Json&& other) {
        tag = other.tag;
        switch (tag) {
            case Bool:   bval = other.bval; break;
            case Number: nval = other.nval; break;
            case String:
                if (other.hstr) { hstr = other.hstr; other.hstr = nullptr; }
                else { memcpy(sso, other.sso, sizeof(sso)); }
                break;
            case Array:  arr = other.arr; other.arr = nullptr; break;
            case Object: obj = other.obj; other.obj = nullptr; break;
            default: break;
        }
        other.tag = Null;
    }

    void copy_from(const Json& other) {
        tag = other.tag;
        switch (tag) {
            case Bool:   bval = other.bval; break;
            case Number: nval = other.nval; break;
            case String:
                if (other.hstr) hstr = new std::string(*other.hstr);
                else { memcpy(sso, other.sso, sizeof(sso)); }
                break;
            case Array:  arr = new std::vector<Json>(*other.arr); break;
            case Object: obj = new std::vector<std::pair<std::string,Json>>(*other.obj); break;
            default: break;
        }
    }

    void str_set(const char* s, size_t len) {
        if (len < sizeof(sso)) { memcpy(sso, s, len); sso[len] = '\0'; }
        else { hstr = new std::string(s, len); }
    }

    // ═══ Парсер (статический) ════════════════════════════════════════

    static void skip_ws(const char*& p) {
        while (*p == ' ' || *p == '\t' || *p == '\n' || *p == '\r') p++;
    }

    static std::string parse_quoted(const char*& p) {
        if (*p != '"') return "";
        p++;
        std::string out; out.reserve(64);
        while (*p && *p != '"') {
            if (*p == '\\') {
                p++;
                switch (*p) {
                    case '"':  out += '"';  break;
                    case '\\': out += '\\'; break;
                    case '/':  out += '/';  break;
                    case 'n':  out += '\n'; break;
                    case 'r':  out += '\r'; break;
                    case 't':  out += '\t'; break;
                    default:   out += '\\'; out += *p; break;
                }
            } else { out += *p; }
            p++;
        }
        if (*p == '"') p++;
        return out;
    }

    static Json parse_value(const char*& p) {
        skip_ws(p);
        if (!*p) return Json();

        switch (*p) {
            case 'n': if (strncmp(p, "null", 4) == 0) { p += 4; return Json(); } break;
            case 't': if (strncmp(p, "true", 4) == 0) { p += 4; return Json(true); } break;
            case 'f': if (strncmp(p, "false", 5) == 0) { p += 5; return Json(false); } break;
            case '"': return Json(parse_quoted(p));
            case '[': {
                p++;
                Json a; a.tag = Array; a.arr = new std::vector<Json>();
                skip_ws(p);
                while (*p && *p != ']') {
                    a.arr->push_back(parse_value(p));
                    skip_ws(p);
                    if (*p == ',') { p++; skip_ws(p); }
                }
                if (*p == ']') p++;
                return a;
            }
            case '{': {
                p++;
                Json o; o.tag = Object; o.obj = new std::vector<std::pair<std::string,Json>>();
                skip_ws(p);
                while (*p && *p != '}') {
                    skip_ws(p);
                    std::string key = parse_quoted(p);
                    skip_ws(p);
                    if (*p == ':') p++;
                    skip_ws(p);
                    o.obj->emplace_back(key, parse_value(p));
                    skip_ws(p);
                    if (*p == ',') { p++; skip_ws(p); }
                }
                if (*p == '}') p++;
                return o;
            }
            default: {
                char* end = nullptr;
                double num = strtod(p, &end);
                if (end > p) { p = end; return Json(num); }
                p++; return Json();
            }
        }
        return Json();
    }

    // ═══ Сериализатор ════════════════════════════════════════════════

    static void json_escape(std::string& out, const char* s) {
        out += '"';
        for (const char* c = s; *c; c++) {
            switch (*c) {
                case '"':  out += "\\\""; break;
                case '\\': out += "\\\\"; break;
                case '\n': out += "\\n";  break;
                case '\r': out += "\\r";  break;
                case '\t': out += "\\t";  break;
                default:   out += *c;
            }
        }
        out += '"';
    }

    static void stringify(const Json& j, std::string& out) {
        switch (j.tag) {
            case Null:   out += "null"; break;
            case Bool:   out += j.bval ? "true" : "false"; break;
            case Number: {
                char buf[32];
                snprintf(buf, sizeof(buf), "%.6g", j.nval);
                out += buf;
                break;
            }
            case String: json_escape(out, j.as_string()); break;
            case Array:
                out += '[';
                for (size_t i = 0; i < j.arr->size(); i++) {
                    if (i) out += ',';
                    stringify((*j.arr)[i], out);
                }
                out += ']';
                break;
            case Object:
                out += '{';
                if (j.obj) {
                    bool first = true;
                    for (auto& kv : *j.obj) {
                        if (!first) out += ',';
                        first = false;
                        json_escape(out, kv.first.c_str());
                        out += ':';
                        stringify(kv.second, out);
                    }
                }
                out += '}';
                break;
        }
    }
};

} // namespace mcp
