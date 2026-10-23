// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

#ifdef STUDIO_MCP_SERVER

#include "mcp_server.h"
#include <cstdio>
#include <unistd.h>

// ── Таблица инструментов ────────────────────────────────────────────────

static const McpTool s_tools[] = {
    {"studio_screenshot",
     "Capture a screenshot of the Studio viewport, window, or full screen as PNG",
     R"({"type":"object","properties":{"target":{"type":"string","enum":["viewport","window","fullscreen"]},"width":{"type":"integer"},"height":{"type":"integer"}}})"},

    {"studio_get_state",
     "Read simulation state: V_m, spikes, segment info, or widget tree",
     R"({"type":"object","properties":{"what":{"type":"string","enum":["simulation","widgets","all"]}}})"},

    {"studio_get_segment",
     "Get detailed info about a specific segment by ID",
     R"({"type":"object","properties":{"id":{"type":"integer"}},"required":["id"]})"},

    {"studio_click",
     "Simulate mouse click at window coordinates",
     R"({"type":"object","properties":{"x":{"type":"number"},"y":{"type":"number"},"button":{"type":"string","enum":["left","right","middle"]}},"required":["x","y"]})"},

    {"studio_key",
     "Simulate keyboard key press (GLFW key names: A, Escape, F5, etc.)",
     R"({"type":"object","properties":{"key":{"type":"string"},"mods":{"type":"string"}},"required":["key"]})"},

    {"studio_menu",
     "Execute a menu command by path",
     R"({"type":"object","properties":{"path":{"type":"array","items":{"type":"string"}}},"required":["path"]})"},
};

const std::vector<McpTool>& McpServer::tools() {
    static std::vector<McpTool> v(s_tools, s_tools + sizeof(s_tools)/sizeof(s_tools[0]));
    return v;
}

// ── Base64 ────────────────────────────────────────────────────────────────

static const char b64_table[] =
    "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";

std::string McpServer::base64_encode(const uint8_t* data, size_t len) {
    std::string out;
    out.reserve(((len + 2) / 3) * 4);
    for (size_t i = 0; i < len; i += 3) {
        uint32_t v = (uint32_t)(data[i]) << 16;
        if (i + 1 < len) v |= (uint32_t)(data[i + 1]) << 8;
        if (i + 2 < len) v |= (uint32_t)(data[i + 2]);
        out += b64_table[(v >> 18) & 0x3F];
        out += b64_table[(v >> 12) & 0x3F];
        out += (i + 1 < len) ? b64_table[(v >> 6) & 0x3F] : '=';
        out += (i + 2 < len) ? b64_table[v & 0x3F] : '=';
    }
    return out;
}

// ── Конструктор/деструктор ───────────────────────────────────────────────

McpServer::McpServer() {}
McpServer::~McpServer() { stop(); }

void McpServer::start() {
    if (running_.load()) return;
    running_.store(true);
    thread_ = std::thread(&McpServer::loop, this);
}

void McpServer::stop() {
    running_.store(false);
    if (thread_.joinable()) thread_.join();
}

// ── Главный цикл ─────────────────────────────────────────────────────────

void McpServer::loop() {
    std::string line;
    line.reserve(65536);

    while (running_.load()) {
        line.clear();
        // Читаем строку из stdin (JSON-RPC — одна строка на запрос)
        int c;
        while ((c = getchar()) != EOF && c != '\n') {
            line += (char)c;
        }
        if (c == EOF) {
            if (line.empty()) break; // EOF без данных — выходим
            // Иначе обработаем последнюю строку
        }
        if (line.empty()) continue;

        auto req = mcp::Json::parse(line.c_str());
        auto resp = handle_request(req);
        send_response(resp);
    }
}

// ── Отправка ответа ──────────────────────────────────────────────────────

void McpServer::send_response(const mcp::Json& resp) {
    std::lock_guard<std::mutex> lock(write_mutex_);
    std::string json = resp.to_string();
    fprintf(stdout, "%s\n", json.c_str());
    fflush(stdout);
}

// ── Диспетчеризация ─────────────────────────────────────────────────────

mcp::Json McpServer::handle_request(const mcp::Json& req) {
    mcp::Json resp;
    resp.set("jsonrpc", mcp::Json("2.0"));

    // Копируем id из запроса
    if (auto* id = req.find("id")) {
        if (id->is_number()) resp.set("id", mcp::Json(id->as_number()));
        else if (id->is_string()) resp.set("id", mcp::Json(id->as_string()));
        else resp.set("id", mcp::Json(nullptr));
    }

    const char* method = req.get_string("method");
    if (!method || !*method) {
        mcp::Json err; err.set("code", mcp::Json(-32600)); err.set("message", mcp::Json("Invalid Request: missing method"));
        resp.set("error", std::move(err));
        return resp;
    }

    // ── MCP Protocol Methods ──────────────────────────────────────
    if (strcmp(method, "initialize") == 0) {
        mcp::Json result;
        result.set("protocolVersion", mcp::Json("2024-11-05"));
        mcp::Json info; info.set("name", mcp::Json("BioNeuronStudio MCP")); info.set("version", mcp::Json("1.0.0"));
        result.set("serverInfo", std::move(info));
        mcp::Json caps; mcp::Json tools_cap; tools_cap.set("listChanged", mcp::Json(false));
        caps.set("tools", std::move(tools_cap));
        result.set("capabilities", std::move(caps));
        resp.set("result", std::move(result));
        return resp;
    }

    if (strcmp(method, "notifications/initialized") == 0) {
        // No response needed for notifications
        return mcp::Json();
    }

    if (strcmp(method, "tools/list") == 0) {
        resp.set("result", handle_tools_list());
        return resp;
    }

    if (strcmp(method, "tools/call") == 0) {
        auto* params = req.find("params");
        if (!params || !params->is_object()) {
            { mcp::Json err; err.set("code", mcp::Json(-32602)); err.set("message", mcp::Json("Invalid params")); resp.set("error", std::move(err)); }
            return resp;
        }
        resp.set("result", handle_tools_call(*params));
        return resp;
    }

    // ── Unknown method ────────────────────────────────────────────
    { mcp::Json err; err.set("code", mcp::Json(-32601)); err.set("message", mcp::Json(std::string("Method not found: ") + method)); resp.set("error", std::move(err)); }
    return resp;
}

// ── tools/list ───────────────────────────────────────────────────────────

mcp::Json McpServer::handle_tools_list() {
    mcp::Json result;
    result.set("tools", mcp::Json());
    auto& arr = *result.find("tools");
    arr.tag = mcp::Json::Array;
    arr.arr = new std::vector<mcp::Json>();

    for (auto& t : tools()) {
        mcp::Json tool;
        tool.set("name", mcp::Json(t.name));
        tool.set("description", mcp::Json(t.description));
        tool.set("inputSchema", mcp::Json::parse(t.input_schema));
        arr.arr->push_back(std::move(tool));
    }

    // Оборачиваем в MCP content формат: {content: [{type: "text", text: "..."}]}
    mcp::Json wrapped;
    wrapped.set("content", mcp::Json());
    auto& content = *wrapped.find("content");
    content.tag = mcp::Json::Array;
    content.arr = new std::vector<mcp::Json>();

    mcp::Json text_item;
    text_item.set("type", mcp::Json("text"));
    text_item.set("text", mcp::Json(result.to_string().c_str()));
    content.arr->push_back(std::move(text_item));

    return wrapped;
}

// ── tools/call ──────────────────────────────────────────────────────────

mcp::Json McpServer::handle_tools_call(const mcp::Json& params) {
    const char* name = params.get_string("name");
    auto* args = params.find("arguments");

    mcp::Json content_arr;
    content_arr.tag = mcp::Json::Array;
    content_arr.arr = new std::vector<mcp::Json>();

    auto add_text = [&](const char* text) {
        mcp::Json item;
        item.set("type", mcp::Json("text"));
        item.set("text", mcp::Json(text));
        content_arr.arr->push_back(std::move(item));
    };

    auto add_image = [&](const uint8_t* data, size_t len, int w, int h) {
        mcp::Json item;
        item.set("type", mcp::Json("image"));
        item.set("data", mcp::Json(base64_encode(data, len).c_str()));
        item.set("mimeType", mcp::Json("image/png"));
        // Метаданные в объекте
        mcp::Json meta;
        meta.set("width", mcp::Json(w));
        meta.set("height", mcp::Json(h));
        item.set("metadata", std::move(meta));
        content_arr.arr->push_back(std::move(item));
    };

    auto add_error = [&](const char* msg) {
        mcp::Json item;
        item.set("type", mcp::Json("text"));
        item.set("text", mcp::Json(std::string("Error: ") + msg));
        content_arr.arr->push_back(std::move(item));
    };

    // ── studio_screenshot ──────────────────────────────────────────
    if (strcmp(name, "studio_screenshot") == 0) {
        if (!on_screenshot) { add_error("screenshot callback not set"); }
        else {
            int w = args ? (int)args->get_number("width", 1280) : 1280;
            int h = args ? (int)args->get_number("height", 720) : 720;
            auto rgb = on_screenshot(w, h);
            if (rgb.empty()) {
                add_error("screenshot failed (no OpenGL context?)");
            } else {
                add_image(rgb.data(), rgb.size(), w, h);
            }
        }
    }
    // ── studio_get_state ───────────────────────────────────────────
    else if (strcmp(name, "studio_get_state") == 0) {
        if (!on_get_state) { add_error("get_state callback not set"); }
        else {
            const char* what = args ? args->get_string("what", "simulation") : "simulation";
            auto state = on_get_state(what);
            add_text(state.to_string().c_str());
        }
    }
    // ── studio_get_segment ─────────────────────────────────────────
    else if (strcmp(name, "studio_get_segment") == 0) {
        if (!on_get_state) { add_error("get_state callback not set"); }
        else if (!args || !args->find("id")) { add_error("missing 'id' argument"); }
        else {
            auto state = on_get_state(std::string("segment:") + std::to_string(args->as_int()));
            add_text(state.to_string().c_str());
        }
    }
    // ── studio_click ───────────────────────────────────────────────
    else if (strcmp(name, "studio_click") == 0) {
        if (!on_click) { add_error("click callback not set"); }
        else if (!args) { add_error("missing x,y arguments"); }
        else {
            double x = args->get_number("x");
            double y = args->get_number("y");
            const char* btn = args->get_string("button", "left");
            bool ok = on_click(x, y, btn);
            add_text(ok ? "click OK" : "click failed");
        }
    }
    // ── studio_key ─────────────────────────────────────────────────
    else if (strcmp(name, "studio_key") == 0) {
        if (!on_key) { add_error("key callback not set"); }
        else if (!args) { add_error("missing 'key' argument"); }
        else {
            const char* key = args->get_string("key");
            const char* mods = args->get_string("mods", "");
            bool ok = on_key(key, mods);
            add_text(ok ? "key OK" : "key failed");
        }
    }
    // ── studio_menu ────────────────────────────────────────────────
    else if (strcmp(name, "studio_menu") == 0) {
        if (!on_menu) { add_error("menu callback not set"); }
        else if (!args || !args->find("path")) { add_error("missing 'path' argument"); }
        else {
            std::string path_json = (*args->find("path")).to_string();
            bool ok = on_menu(path_json.c_str());
            add_text(ok ? "menu OK" : "menu failed");
        }
    }
    else {
        add_error((std::string("Unknown tool: ") + name).c_str());
    }

    mcp::Json wrapped;
    wrapped.set("content", std::move(content_arr));
    return wrapped;
}

#endif // STUDIO_MCP_SERVER
