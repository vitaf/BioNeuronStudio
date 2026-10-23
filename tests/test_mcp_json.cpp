// Copyright (c) 2026 Фешин Виталий Александрович / Vitaly Alexandrovich Feshin.
// E-mail: feshin2004@mail.ru, vfeshin@mindcopy.ru. Тел.: +7(918)345-75-18.
// Краснодар, Россия / Krasnodar, Russia. Все права защищены. All rights reserved.

// Тесты mcp_json.h — парсинг и сериализация JSON без зависимостей.
#include <gtest/gtest.h>
#include "mcp_json.h"

using namespace mcp;

// ═══════════════════════════════════════════════════════════════════════════════
// Парсинг
// ═══════════════════════════════════════════════════════════════════════════════

TEST(McpJson, ParseNull) {
    auto j = Json::parse("null");
    EXPECT_TRUE(j.is_null());
}

TEST(McpJson, ParseBool) {
    auto t = Json::parse("true");
    EXPECT_TRUE(t.is_bool());
    EXPECT_TRUE(t.as_bool());

    auto f = Json::parse("false");
    EXPECT_TRUE(f.is_bool());
    EXPECT_FALSE(f.as_bool());
}

TEST(McpJson, ParseNumber) {
    auto j = Json::parse("42.5");
    EXPECT_TRUE(j.is_number());
    EXPECT_DOUBLE_EQ(j.as_number(), 42.5);

    auto neg = Json::parse("-3.14");
    EXPECT_DOUBLE_EQ(neg.as_number(), -3.14);
}

TEST(McpJson, ParseString) {
    auto j = Json::parse(R"("hello world")");
    EXPECT_TRUE(j.is_string());
    EXPECT_STREQ(j.as_string(), "hello world");
}

TEST(McpJson, ParseStringWithEscapes) {
    auto j = Json::parse(R"("hello\nworld\t\"quoted\"")");
    EXPECT_STREQ(j.as_string(), "hello\nworld\t\"quoted\"");
}

TEST(McpJson, ParseEmptyArray) {
    auto j = Json::parse("[]");
    EXPECT_TRUE(j.is_array());
    EXPECT_EQ(j.arr_size(), 0u);
}

TEST(McpJson, ParseArray) {
    auto j = Json::parse("[1, 2, 3]");
    EXPECT_TRUE(j.is_array());
    EXPECT_EQ(j.arr_size(), 3u);
    EXPECT_DOUBLE_EQ(j[0].as_number(), 1.0);
    EXPECT_DOUBLE_EQ(j[1].as_number(), 2.0);
    EXPECT_DOUBLE_EQ(j[2].as_number(), 3.0);
}

TEST(McpJson, ParseNestedArray) {
    auto j = Json::parse("[[1,2],[3,4]]");
    ASSERT_EQ(j.arr_size(), 2u);
    EXPECT_EQ(j[0].arr_size(), 2u);
    EXPECT_EQ(j[1].arr_size(), 2u);
}

TEST(McpJson, ParseEmptyObject) {
    auto j = Json::parse("{}");
    EXPECT_TRUE(j.is_object());
    EXPECT_EQ(j.obj_size(), 0u);
}

TEST(McpJson, ParseObject) {
    auto j = Json::parse(R"({"key":"value","num":42})");
    ASSERT_TRUE(j.is_object());
    EXPECT_STREQ(j.get_string("key"), "value");
    EXPECT_DOUBLE_EQ(j.get_number("num"), 42.0);
}

TEST(McpJson, ParseNestedObject) {
    auto j = Json::parse(R"({"outer":{"inner":true}})");
    auto* inner = j.find("outer");
    ASSERT_TRUE(inner != nullptr);
    EXPECT_TRUE(inner->get_bool("inner"));
}

TEST(McpJson, ParseMixed) {
    auto j = Json::parse(R"({"name":"test","values":[1,2],"flag":true,"meta":{"ver":2}})");
    EXPECT_STREQ(j.get_string("name"), "test");
    EXPECT_TRUE(j.get_bool("flag"));
    auto* vals = j.find("values");
    ASSERT_TRUE(vals != nullptr);
    EXPECT_EQ(vals->arr_size(), 2u);
    auto* meta = j.find("meta");
    ASSERT_TRUE(meta != nullptr);
    EXPECT_DOUBLE_EQ(meta->get_number("ver"), 2.0);
}

TEST(McpJson, ParseWhitespace) {
    auto j = Json::parse("  {  \"a\"  :  1  ,  \"b\"  :  2  }  ");
    EXPECT_DOUBLE_EQ(j.get_number("a"), 1.0);
    EXPECT_DOUBLE_EQ(j.get_number("b"), 2.0);
}

TEST(McpJson, ParseGarbage) {
    auto j = Json::parse("not json");
    EXPECT_TRUE(j.is_null());
}

TEST(McpJson, ParseMissingField) {
    auto j = Json::parse(R"({"a":1})");
    EXPECT_EQ(j.find("b"), nullptr);
    EXPECT_STREQ(j.get_string("b", "default"), "default");
    EXPECT_DOUBLE_EQ(j.get_number("b", 99.0), 99.0);
    EXPECT_TRUE(j.get_bool("b", true));
}

// ═══════════════════════════════════════════════════════════════════════════════
// Сериализация
// ═══════════════════════════════════════════════════════════════════════════════

TEST(McpJson, SerializeNull) {
    Json j;
    EXPECT_EQ(j.to_string(), "null");
}

TEST(McpJson, SerializeBool) {
    EXPECT_EQ(Json(true).to_string(), "true");
    EXPECT_EQ(Json(false).to_string(), "false");
}

TEST(McpJson, SerializeNumber) {
    EXPECT_EQ(Json(42).to_string(), "42");  // 42.000000 rounded
}

TEST(McpJson, SerializeString) {
    EXPECT_EQ(Json("hello").to_string(), R"("hello")");
}

TEST(McpJson, SerializeStringWithQuotes) {
    auto s = Json("say \"hi\"").to_string();
    EXPECT_TRUE(s.find("\\\"hi\\\"") != std::string::npos);
}

TEST(McpJson, SerializeArray) {
    Json arr;
    arr.push_back(Json(1));
    arr.push_back(Json(2));
    arr.push_back(Json(3));
    auto s = arr.to_string();
    EXPECT_TRUE(s.find("[1,2,3]") != std::string::npos || s.find("[1,2,3]") != std::string::npos);
}

TEST(McpJson, SerializeObject) {
    Json obj;
    obj.set("a", Json(1));
    obj.set("b", Json("text"));
    auto s = obj.to_string();
    EXPECT_TRUE(s.find("\"a\"") != std::string::npos);
    EXPECT_TRUE(s.find("\"b\"") != std::string::npos);
}

TEST(McpJson, Roundtrip) {
    const char* input = R"({"method":"tools/call","params":{"name":"test","args":{"x":10,"y":20}},"id":1})";
    auto j = Json::parse(input);
    EXPECT_TRUE(j.is_object());
    EXPECT_STREQ(j.get_string("method"), "tools/call");
    auto* params = j.find("params");
    ASSERT_TRUE(params != nullptr);
    EXPECT_STREQ(params->get_string("name"), "test");
}

// ═══════════════════════════════════════════════════════════════════════════════
// Move / Copy семантика
// ═══════════════════════════════════════════════════════════════════════════════

TEST(McpJson, MoveConstructor) {
    Json original = Json::parse(R"({"key":"value"})");
    Json moved(std::move(original));
    EXPECT_STREQ(moved.get_string("key"), "value");
    EXPECT_TRUE(original.is_null());
}

TEST(McpJson, CopyConstructor) {
    Json original = Json::parse(R"({"key":"value"})");
    Json copied(original);
    EXPECT_STREQ(original.get_string("key"), "value");
    EXPECT_STREQ(copied.get_string("key"), "value");
}

TEST(McpJson, VectorOfJson) {
    std::vector<Json> arr;
    arr.push_back(Json(1));
    arr.push_back(Json("two"));
    arr.push_back(Json::parse("[3,4]"));
    EXPECT_EQ(arr.size(), 3u);
    EXPECT_DOUBLE_EQ(arr[0].as_number(), 1.0);
    EXPECT_STREQ(arr[1].as_string(), "two");
    EXPECT_TRUE(arr[2].is_array());
}

// ═══════════════════════════════════════════════════════════════════════════════
// SSO edge case: строки длиннее 47 символов
// ═══════════════════════════════════════════════════════════════════════════════

TEST(McpJson, LongStringSSO) {
    std::string long_str(100, 'x');
    Json j(long_str);
    EXPECT_TRUE(j.is_string());
    EXPECT_EQ(strlen(j.as_string()), 100u);
}

TEST(McpJson, RoundtripLongString) {
    std::string input = R"({"data":")" + std::string(80, 'y') + R"("})";
    auto j = Json::parse(input.c_str());
    EXPECT_EQ(strlen(j.get_string("data")), 80u);
}

// ═══════════════════════════════════════════════════════════════════════════════
// MCP Protocol: инициализация
// ═══════════════════════════════════════════════════════════════════════════════

TEST(McpJson, ProtocolInitialize) {
    auto req = Json::parse(R"({"jsonrpc":"2.0","method":"initialize","id":1})");
    EXPECT_DOUBLE_EQ(req.get_number("id"), 1.0);
    EXPECT_STREQ(req.get_string("method"), "initialize");
}

TEST(McpJson, ProtocolToolsList) {
    auto req = Json::parse(R"({"jsonrpc":"2.0","method":"tools/list","id":2})");
    EXPECT_STREQ(req.get_string("method"), "tools/list");
}

TEST(McpJson, ProtocolToolsCall) {
    auto req = Json::parse(R"({"jsonrpc":"2.0","method":"tools/call","params":{"name":"studio_screenshot","arguments":{"target":"viewport"}},"id":3})");
    auto* params = req.find("params");
    ASSERT_TRUE(params != nullptr);
    EXPECT_STREQ(params->get_string("name"), "studio_screenshot");
    auto* args = params->find("arguments");
    ASSERT_TRUE(args != nullptr);
    EXPECT_STREQ(args->get_string("target"), "viewport");
}

// ═══════════════════════════════════════════════════════════════════════════════
// Построение JSON (программное создание запросов/ответов)
// ═══════════════════════════════════════════════════════════════════════════════

TEST(McpJson, BuildResponse) {
    Json resp;
    resp.set("jsonrpc", Json("2.0"));
    resp.set("id", Json(1));
    resp.set("result", Json::parse(R"({"content":[{"type":"text","text":"OK"}]})"));
    auto s = resp.to_string();
    EXPECT_TRUE(s.find("\"jsonrpc\"") != std::string::npos);
    EXPECT_TRUE(s.find("\"result\"") != std::string::npos);
}

TEST(McpJson, BuildError) {
    Json resp;
    resp.set("jsonrpc", Json("2.0"));
    resp.set("id", Json(1));
    Json err;
    err.set("code", Json(-32600));
    err.set("message", Json("Invalid Request"));
    resp.set("error", std::move(err));
    auto s = resp.to_string();
    EXPECT_TRUE(s.find("\"error\"") != std::string::npos);
    EXPECT_TRUE(s.find("-32600") != std::string::npos);
}
