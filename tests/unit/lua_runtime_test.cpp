#include "lua/lua_runtime.h"

#include <doctest/doctest.h>

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <cstring>
#include <limits>
#include <memory>
#include <vector>

extern "C" {
#include <lua.h>
}

namespace {

bool Evaluate_(const char *source, const char *source_name,
               orion2re::lua::s_lua_result *result,
               const orion2re::lua::s_lua_limits *limits = nullptr)
{
    const orion2re::lua::s_lua_limits default_limits;
    return orion2re::lua::Evaluate_Module(
        source, std::strlen(source), source_name,
        limits != nullptr ? limits : &default_limits, result);
}

}

TEST_CASE("Lua allocator preserves alignment data and payload accounting") {
    using namespace orion2re::lua;
    const s_lua_limits limits;
    s_lua_result result;
    s_lua_runtime_state* state = nullptr;
    REQUIRE(Create_Runtime_State(&limits, &state, &result));
    std::unique_ptr<s_lua_runtime_state, decltype(&Destroy_Runtime_State)> runtime(
        state, Destroy_Runtime_State);
    lua_State* lua_state = Get_Runtime_State_Handle(state);
    lua_gc(lua_state, LUA_GCSTOP);

    const auto no_op = [](lua_State*, void*) { return 0; };
    REQUIRE(Execute_Runtime_Operation(state, no_op, nullptr, &result));
    const std::size_t baseline = result.remaining_allocator_bytes;
    void* allocator_state = nullptr;
    const lua_Alloc allocator = lua_getallocf(lua_state, &allocator_state);
    std::size_t size = 0;
    const auto free_block = [&](void* pointer) {
        allocator(allocator_state, pointer, size, 0);
    };
    std::unique_ptr<void, decltype(free_block)> block(nullptr, free_block);

    for (std::size_t requested : {1u, 17u, 257u, 4097u, 7u}) {
        CAPTURE(requested);
        void* resized = allocator(allocator_state, block.get(), size, requested);
        REQUIRE(resized != nullptr);
        block.release();
        block.reset(resized);
        CHECK(reinterpret_cast<std::uintptr_t>(resized) % alignof(std::max_align_t) == 0);
        const auto* bytes = static_cast<const unsigned char*>(resized);
        for (std::size_t index = 0; index < std::min(size, requested); ++index) {
            CHECK(bytes[index] == 0xA5);
        }
        size = requested;
        std::memset(resized, 0xA5, size);
        REQUIRE(Execute_Runtime_Operation(state, no_op, nullptr, &result));
        CHECK(result.remaining_allocator_bytes == baseline + size);
    }

    for (std::size_t rejected : {limits.allocator_bytes + 1,
             std::numeric_limits<std::size_t>::max()}) {
        CHECK(allocator(allocator_state, block.get(), size, rejected) == nullptr);
        const auto* bytes = static_cast<const unsigned char*>(block.get());
        for (std::size_t index = 0; index < size; ++index) {
            CHECK(bytes[index] == 0xA5);
        }
        REQUIRE(Execute_Runtime_Operation(state, no_op, nullptr, &result));
        CHECK(result.remaining_allocator_bytes == baseline + size);
    }

    block.reset();
    CHECK(allocator(allocator_state, nullptr, 0, 0) == nullptr);
    REQUIRE(Execute_Runtime_Operation(state, no_op, nullptr, &result));
    CHECK(result.remaining_allocator_bytes == baseline);
}

TEST_CASE("Lua runtime allocates aligned userdata with and without user values") {
    using namespace orion2re::lua;
    const s_lua_limits limits;
    s_lua_result result;
    s_lua_runtime_state* state = nullptr;
    REQUIRE(Create_Runtime_State(&limits, &state, &result));
    std::unique_ptr<s_lua_runtime_state, decltype(&Destroy_Runtime_State)> runtime(
        state, Destroy_Runtime_State);
    const auto create_userdata = [](lua_State* lua_state, void*) {
        for (int user_values : {0, 1, 3}) {
            void* payload = lua_newuserdatauv(lua_state, sizeof(std::max_align_t), user_values);
            // Lua 5.5.1 aligns userdata payloads with user values to
            // max_align_t (LUAI_MAXALIGN gained long double); 5.5.0
            // payloads for such userdata are only 8-byte aligned.
            // The runtime itself only creates userdata without user
            // values, which is max_align_t-aligned on both versions.
            const std::size_t expected_alignment =
                (user_values == 0 || LUA_VERSION_RELEASE_NUM >= 50501)
                    ? alignof(std::max_align_t)
                    : 8;
            CHECK(reinterpret_cast<std::uintptr_t>(payload) % expected_alignment == 0);
            std::memset(payload, 0xA5, sizeof(std::max_align_t));
            CHECK(lua_rawlen(lua_state, -1) == sizeof(std::max_align_t));
            lua_pop(lua_state, 1);
        }
        return 0;
    };
    REQUIRE(Execute_Runtime_Operation(state, create_userdata, nullptr, &result));
}

TEST_CASE("Lua runtime evaluates signed 64-bit integer modules")
{
    orion2re::lua::s_lua_result result;
    REQUIRE(Evaluate_(
        "local function midpoint(left, right)\n"
        "    return (left + right) // 2\n"
        "end\n"
        "return midpoint(-9, 4)\n",
        "mods/example/scripts/math.lua", &result));

    CHECK(result.value_kind == orion2re::lua::LUA_VALUE_INTEGER);
    CHECK(result.integer_value == -3);
    CHECK(result.remaining_allocator_bytes == 0);
}

TEST_CASE("Lua runtime rejects floating language features in nested functions")
{
    struct s_rejected_source {
        const char *source;
        const char *message;
    };
    const s_rejected_source rejected[] = {
        {"return function() return 1.0 end", "floating-point values"},
        {"return function() return 1e2 end", "floating-point values"},
        {"return function() return 0x1p2 end", "floating-point values"},
        {"return function() return .5 end", "floating-point values"},
        {"return function() return -0.0 end", "floating-point values"},
        {"return function() return 0x1.8p1 end", "floating-point values"},
        {"return function() return 3 / 2 end", "floating-point values"},
        {"return function() return 2 ^ 3 end", "floating-point values"},
        {"return function(left, right) return left / right end", "operator '/'"},
        {"return function(base, exponent) return base ^ exponent end", "operator '^'"},
        {"return function(value) return value / 2 end", "operator '/'"},
        {"return function(value) return value ^ 2 end", "operator '^'"},
        {"return function() return 9223372036854775808 end", "floating-point values"},
    };

    for (const auto &entry : rejected) {
        CAPTURE(entry.source);
        orion2re::lua::s_lua_result result;
        CHECK_FALSE(Evaluate_(entry.source, "profile.lua", &result));
        CAPTURE(result.diagnostic);
        CHECK(result.error == orion2re::lua::LUA_ERROR_LANGUAGE_PROFILE);
        CHECK(result.diagnostic.find(entry.message) != std::string::npos);
    }
}

TEST_CASE("Lua compiled profile ignores operators and numbers in text and comments")
{
    orion2re::lua::s_lua_result result;
    REQUIRE(Evaluate_(
        "-- 1.5 / 2 ^ 3\n"
        "local short = '1.5 / 2 ^ 3'\n"
        "local long = [=[1.5 / 2 ^ 3]=]\n"
        "return short == long\n",
        "text.lua", &result));

    CHECK(result.value_kind == orion2re::lua::LUA_VALUE_BOOLEAN);
    CHECK(result.boolean_value);
}

TEST_CASE("Lua compiled profile reports nested source lines before execution")
{
    orion2re::lua::s_lua_result result;
    CHECK_FALSE(Evaluate_(
        "error('module must not execute')\n"
        "local function hidden()\n"
        "    local ratio = 3 / 2\n"
        "    return ratio\n"
        "end\n"
        "return hidden\n",
        "mods/example/scripts/nested.lua", &result));

    CHECK(result.error == orion2re::lua::LUA_ERROR_LANGUAGE_PROFILE);
    CHECK(result.diagnostic.find("mods/example/scripts/nested.lua:3") !=
          std::string::npos);
    CHECK(result.diagnostic.find("floating-point values") != std::string::npos);
}

TEST_CASE("Lua compiled profile rejects float immediates in ordered comparisons")
{
    orion2re::lua::s_lua_result result;
    CHECK_FALSE(Evaluate_(
        "local saved\n"
        "local value = setmetatable({}, {\n"
        "    __lt = function(_, right) saved = right; return false end,\n"
        "})\n"
        "local ignored = value < 1.0\n"
        "return saved\n",
        "comparison.lua", &result));

    CHECK(result.error == orion2re::lua::LUA_ERROR_LANGUAGE_PROFILE);
    CHECK(result.diagnostic.find("comparison.lua:5") != std::string::npos);
    CHECK(result.diagnostic.find("floating-point values") != std::string::npos);
}

TEST_CASE("Lua compiled profile rejects float-tagged equality immediates")
{
    orion2re::lua::s_lua_result result;
    CHECK_FALSE(Evaluate_("local value = {}; return value == 1.0",
                          "equality.lua", &result));

    CHECK(result.error == orion2re::lua::LUA_ERROR_LANGUAGE_PROFILE);
    CHECK(result.diagnostic.find("equality.lua:1") != std::string::npos);
}

TEST_CASE("Lua compiled profile locates floats after mixed constants") {
    for (int label_count : {1, 2, 3, 8}) {
        CAPTURE(label_count);
        std::string source =
            "error('module must not execute')\n"
            "return function()\n"
            "local labels = {\n";
        for (int index = 0; index < label_count; ++index) {
            source += "'label_" + std::to_string(index) + "',\n";
        }
        source += "}\n";
        const auto float_line = std::count(source.begin(), source.end(), '\n') + 1;
        source +=
            "local value = 1.25\n"
            "return labels, value\n"
            "end\n";

        orion2re::lua::s_lua_result result;
        CHECK_FALSE(Evaluate_(source.c_str(), "constants.lua", &result));
        CAPTURE(result.diagnostic);
        CHECK(result.error == orion2re::lua::LUA_ERROR_LANGUAGE_PROFILE);
        CHECK(result.diagnostic.find("constants.lua:" + std::to_string(float_line) + ":") !=
            std::string::npos);
        CHECK(result.diagnostic.find("floating-point values") != std::string::npos);
    }
}

TEST_CASE("Lua compiled profile distinguishes integer and float comparisons") {
    struct s_number_case {
        const char* text;
        bool is_float;
    };
    const s_number_case numbers[] = {
        {"-1", false},
        {"0", false},
        {"1", false},
        {"-1.0", true},
        {"0.0", true},
        {"1.0", true},
        {"1.25", true},
    };
    for (const char* operation : {"==", "~=", "<", "<=", ">", ">="}) {
        for (const auto& number : numbers) {
            for (bool literal_first : {false, true}) {
                CAPTURE(operation);
                CAPTURE(number.text);
                CAPTURE(literal_first);
                std::string source = "return function(value)\nreturn ";
                source += literal_first ? number.text : "value";
                source += ' ';
                source += operation;
                source += ' ';
                source += literal_first ? "value" : number.text;
                source += "\nend\n";

                orion2re::lua::s_lua_result result;
                const bool accepted = Evaluate_(source.c_str(), "comparisons.lua", &result);
                CAPTURE(result.diagnostic);
                if (number.is_float) {
                    CHECK_FALSE(accepted);
                    CHECK(result.error == orion2re::lua::LUA_ERROR_LANGUAGE_PROFILE);
                    CHECK(result.diagnostic.find("comparisons.lua:2:") != std::string::npos);
                } else {
                    CHECK(accepted);
                    CHECK(result.error == orion2re::lua::LUA_ERROR_NONE);
                }
            }
        }
    }
}

TEST_CASE("Lua compiled profile rejects floats in expressions and assignments") {
    const char* bodies[] = {
        "return value + 1.25",
        "return 1.25 + value",
        "return value - 1.25",
        "return value * 1.25",
        "return value % 1.25",
        "return value // 1.25",
        "return value & 1.25",
        "return math.abs(1.25)",
        "return {1.25}",
        "return {field = 1.25}",
        "local values = {}; values.field = 1.25; return values",
        "local values = {}; values[1] = 1.25; return values",
        "local values = {}; values[value] = 1.25; return values",
        "profile_value = 1.25; return profile_value",
        "for index = 1.25, 2 do end; return true",
        "for index = 1, 2.25 do end; return true",
        "for index = 1, 2, 1.25 do end; return true",
    };
    for (const char* body : bodies) {
        CAPTURE(body);
        const std::string source = std::string("return function(value)\n") + body + "\nend\n";
        orion2re::lua::s_lua_result result;
        CHECK_FALSE(Evaluate_(source.c_str(), "expressions.lua", &result));
        CAPTURE(result.diagnostic);
        CHECK(result.error == orion2re::lua::LUA_ERROR_LANGUAGE_PROFILE);
        CHECK(result.diagnostic.find("expressions.lua:2:") != std::string::npos);
        CHECK(result.diagnostic.find("floating-point values") != std::string::npos);
    }
}

TEST_CASE("Lua compiled profile checks every sibling and nested function") {
    orion2re::lua::s_lua_result result;
    CHECK_FALSE(Evaluate_(
        "error('module must not execute')\n"
        "return {\n"
        "first = function() return 1 end,\n"
        "second = function() return function() return 2 end end,\n"
        "last = function()\n"
        "    return function()\n"
        "        return function(left, right)\n"
        "            return left / right\n"
        "        end\n"
        "    end\n"
        "end,\n"
        "}\n",
        "siblings.lua",
        &result));
    CAPTURE(result.diagnostic);
    CHECK(result.error == orion2re::lua::LUA_ERROR_LANGUAGE_PROFILE);
    CHECK(result.diagnostic.find("siblings.lua:8:") != std::string::npos);
    CHECK(result.diagnostic.find("operator '/'") != std::string::npos);
}

TEST_CASE("Lua compiled profile preserves locations in large functions") {
    std::string source =
        "error('module must not execute')\n"
        "return function()\n"
        "local total = 0\n";
    for (int index = 0; index < 300; ++index) {
        source += "total = total + 1\n";
    }
    source.append(200, '\n');
    const auto float_line = std::count(source.begin(), source.end(), '\n') + 1;
    source +=
        "local value = 1.25\n"
        "return total, value\n"
        "end\n";

    orion2re::lua::s_lua_result result;
    CHECK_FALSE(Evaluate_(source.c_str(), "large_function.lua", &result));
    CAPTURE(result.diagnostic);
    CHECK(result.error == orion2re::lua::LUA_ERROR_LANGUAGE_PROFILE);
    CHECK(result.diagnostic.find("large_function.lua:" + std::to_string(float_line) + ":") !=
        std::string::npos);
}

TEST_CASE("Lua compiled profile accepts large integer chunks and repeated long strings") {
    const std::string text = std::string(256, 'x') + " 1.5 / 2 ^ 3";
    std::string source = "local values = {\n";
    for (int index = 0; index < 160; ++index) {
        source += "'" + text + std::to_string(index) + "',\n";
    }
    source += "}\n";
    source += "local function first() return '" + text + "' end\n";
    source += "local function second() return '" + text + "' end\n";
    source +=
        "local total = 0\n"
        "for index = 1, #values do total = total + index end\n"
        "return #values == 160 and total == 12880 and\n";
    source += "values[1] == '" + text + "0' and\n";
    source += "values[160] == '" + text + "159' and first() == second()\n";

    orion2re::lua::s_lua_result result;
    REQUIRE(Evaluate_(source.c_str(), "large_chunk.lua", &result));
    CHECK(result.value_kind == orion2re::lua::LUA_VALUE_BOOLEAN);
    CHECK(result.boolean_value);
}

TEST_CASE("Lua compiled profile accepts integer boundaries and negative floor division") {
    orion2re::lua::s_lua_result result;
    REQUIRE(Evaluate_(
        "local minimum = -9223372036854775807 - 1\n"
        "local maximum = 9223372036854775807\n"
        "return minimum == math.mininteger and maximum == math.maxinteger and\n"
        "0xffffffffffffffff == -1 and -9 // 2 == -5 and\n"
        "(maximum & 255) == 255 and (1 << 8) == 256\n",
        "integers.lua",
        &result));
    CHECK(result.value_kind == orion2re::lua::LUA_VALUE_BOOLEAN);
    CHECK(result.boolean_value);
}

TEST_CASE("Lua sequences retain standard one-based behavior")
{
    orion2re::lua::s_lua_result result;
    REQUIRE(Evaluate_(
        "local values = { 10, 20 }\n"
        "table.insert(values, 30)\n"
        "return values[1] + values[2] + values[3] + #values\n",
        "sequences.lua", &result));

    CHECK(result.value_kind == orion2re::lua::LUA_VALUE_INTEGER);
    CHECK(result.integer_value == 63);
}

TEST_CASE("Lua runtime exposes only curated libraries")
{
    orion2re::lua::s_lua_result result;
    REQUIRE(Evaluate_(
        "return debug == nil and io == nil and os == nil and package == nil and "
        "coroutine == nil and load == nil and loadfile == nil and "
        "rawset == nil and setmetatable == nil and "
        "string.dump == nil and string.format == nil and math.abs(-7) == 7 and "
        "tonumber('42') == 42 and tonumber('1.5') == nil",
        "sandbox.lua", &result));

    CHECK(result.value_kind == orion2re::lua::LUA_VALUE_BOOLEAN);
    CHECK(result.boolean_value);
}

TEST_CASE("Lua print and msgbox have bounded nonfatal output independent of the host") {
    using namespace orion2re::lua;
    static std::vector<std::string> lines;
    static unsigned int dialogs;
    lines.clear();
    dialogs = 0;
    const s_lua_limits limits;
    s_lua_result result;
    s_lua_runtime_state* state = nullptr;
    REQUIRE(Create_Runtime_State(&limits, &state, &result, "example"));
    constexpr char source[] = R"lua(
        assert(select('#', print('100% %s', nil, true, false, math.mininteger, {}, print)) == 0)
        assert(select('#', msgbox('Héllo\0\n\27\255!')) == 0)
        msgbox('second')
        print(string.rep('x', 1023), 'extra')
        print(string.rep('x', 1023) .. 'é')
        for i = 1, 100 do print(i) end
    )lua";
    CHECK(Execute_Runtime_Source(state, source, sizeof(source) - 1, "main.lua", &result));
    Set_Lua_Output([](const char* package, const char* text, bool dialog) {
        CHECK(std::string(package) == "example");
        lines.emplace_back(text);
        if (dialog) ++dialogs;
    });
    CHECK(Execute_Runtime_Source(state, source, sizeof(source) - 1, "main.lua", &result));
    constexpr char next[] = "msgbox('next invocation')";
    CHECK(Execute_Runtime_Source(state, next, sizeof(next) - 1, "next.lua", &result));
    Set_Lua_Output(nullptr);
    Destroy_Runtime_State(state);
    REQUIRE(lines.size() == 65);
    CHECK(lines[0] == "100% %s\tnil\ttrue\tfalse\t-9223372036854775808\ttable\tfunction");
    CHECK(lines[1] == "Héllo   ?!");
    CHECK(lines[2] == "second");
    CHECK(lines[3].size() == 1024);
    CHECK(lines[4] == std::string(1023, 'x'));
    CHECK(lines.back() == "next invocation");
    CHECK(dialogs == 2);
}

TEST_CASE("Lua runtime cannot produce floats through string coercion") {
    const char* sources[] = {
        "return '1.5' + 1",
        "return 1 + '1.5'",
        "return '1.5' - 1",
        "return '1.5' * 2",
        "return '1.5' % 1",
        "return '1.5' // 1",
        "return -'1.5'",
        "return '2' + 1",
    };
    for (const char* source : sources) {
        CAPTURE(source);
        orion2re::lua::s_lua_result result;
        CHECK_FALSE(Evaluate_(source, "coercion.lua", &result));

        CHECK(result.error == orion2re::lua::LUA_ERROR_RUNTIME);
        CHECK(result.diagnostic.find("coercion.lua:1") != std::string::npos);
    }
}

TEST_CASE("Lua runtime rejects binary chunks")
{
    const std::string bytecode("\x1bLua", 4);
    const orion2re::lua::s_lua_limits limits;
    orion2re::lua::s_lua_result result;
    CHECK_FALSE(orion2re::lua::Evaluate_Module(
        bytecode.data(), bytecode.size(), "binary.lua", &limits, &result));

    CHECK(result.error == orion2re::lua::LUA_ERROR_INVALID_SOURCE);
}

TEST_CASE("Lua runtime enforces source memory and instruction limits")
{
    SUBCASE("source")
    {
        orion2re::lua::s_lua_limits limits;
        limits.source_bytes = 4;
        orion2re::lua::s_lua_result result;
        CHECK_FALSE(Evaluate_("return 1", "large.lua", &result, &limits));
        CHECK(result.error == orion2re::lua::LUA_ERROR_SOURCE_LIMIT);
    }

    SUBCASE("memory")
    {
        orion2re::lua::s_lua_limits limits;
        limits.allocator_bytes = 32 * 1024;
        orion2re::lua::s_lua_result result;
        CHECK_FALSE(Evaluate_(
            "local values = {}\n"
            "for i = 1, 100000 do values[i] = i end\n"
            "return #values\n",
            "memory.lua", &result, &limits));
        CHECK(result.error == orion2re::lua::LUA_ERROR_MEMORY_LIMIT);
        CHECK(result.remaining_allocator_bytes == 0);
    }

    SUBCASE("non-round instruction limit")
    {
        orion2re::lua::s_lua_limits limits;
        limits.instructions = 1501;
        orion2re::lua::s_lua_result result;
        CHECK_FALSE(Evaluate_("while true do end", "loop.lua", &result, &limits));
        CHECK(result.error == orion2re::lua::LUA_ERROR_INSTRUCTION_LIMIT);
        CHECK(result.instructions_consumed == limits.instructions);
    }

    SUBCASE("zero instruction limit")
    {
        orion2re::lua::s_lua_limits limits;
        limits.instructions = 0;
        orion2re::lua::s_lua_result result;
        CHECK_FALSE(Evaluate_("return 1", "zero.lua", &result, &limits));
        CHECK(result.error == orion2re::lua::LUA_ERROR_INSTRUCTION_LIMIT);
    }

    SUBCASE("instructions")
    {
        orion2re::lua::s_lua_limits limits;
        limits.instructions = 2000;
        orion2re::lua::s_lua_result result;
        CHECK_FALSE(Evaluate_("while true do end", "loop.lua", &result, &limits));
        CHECK(result.error == orion2re::lua::LUA_ERROR_INSTRUCTION_LIMIT);
        CHECK(result.instructions_consumed == limits.instructions);
        CHECK(result.diagnostic.find("loop.lua") != std::string::npos);
        CHECK(result.remaining_allocator_bytes == 0);
    }

    SUBCASE("call depth")
    {
        orion2re::lua::s_lua_limits limits;
        limits.lua_call_depth = 20;
        orion2re::lua::s_lua_result result;
        CHECK_FALSE(Evaluate_(
            "local function recurse() return 1 + recurse() end\n"
            "return recurse()\n",
            "recursion.lua", &result, &limits));
        CHECK(result.error == orion2re::lua::LUA_ERROR_STACK_LIMIT);
        CHECK(result.diagnostic.find("recursion.lua") != std::string::npos);
        CHECK(result.remaining_allocator_bytes == 0);
    }
}

TEST_CASE("Lua runtime reports source locations for syntax and runtime errors")
{
    orion2re::lua::s_lua_result syntax;
    CHECK_FALSE(Evaluate_("local value =\n", "broken.lua", &syntax));
    CHECK(syntax.error == orion2re::lua::LUA_ERROR_SYNTAX);
    CHECK(syntax.diagnostic.find("broken.lua:2") != std::string::npos);

    orion2re::lua::s_lua_result runtime;
    CHECK_FALSE(Evaluate_("\nerror('failed')", "failure.lua", &runtime));
    CHECK(runtime.error == orion2re::lua::LUA_ERROR_RUNTIME);
    CHECK(runtime.diagnostic.find("failure.lua:2") != std::string::npos);
}

TEST_CASE("Lua activation requires a table containing callable exports")
{
    const std::vector<std::string> exports = {"run", "report"};
    const orion2re::lua::s_lua_limits limits;
    orion2re::lua::s_lua_result valid;
    const char valid_source[] =
        "return { run = function() end, report = function() end }";
    REQUIRE(orion2re::lua::Evaluate_Module_Exports(
        valid_source, sizeof(valid_source) - 1, "module.lua", exports.data(),
        exports.size(), &limits, &valid));
    CHECK(valid.remaining_allocator_bytes == 0);

    orion2re::lua::s_lua_result not_table;
    const char value_source[] = "return 1";
    CHECK_FALSE(orion2re::lua::Evaluate_Module_Exports(
        value_source, sizeof(value_source) - 1, "value.lua", exports.data(),
        exports.size(), &limits, &not_table));
    CHECK(not_table.error == orion2re::lua::LUA_ERROR_RUNTIME);
    CHECK(not_table.diagnostic.find("must return a table") != std::string::npos);

    orion2re::lua::s_lua_result missing;
    const char missing_source[] = "return { run = function() end }";
    CHECK_FALSE(orion2re::lua::Evaluate_Module_Exports(
        missing_source, sizeof(missing_source) - 1, "missing.lua",
        exports.data(), exports.size(), &limits, &missing));
    CHECK(missing.error == orion2re::lua::LUA_ERROR_RUNTIME);
    CHECK(missing.diagnostic.find("export 'report' must be a function") !=
          std::string::npos);
}