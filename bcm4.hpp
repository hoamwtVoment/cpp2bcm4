#pragma once
#include "json.hpp"
#include "assets.h"
#include <random>
#include <set>
#include <string>
#include <vector>
#include <stdexcept>
namespace bcm {
using namespace std;
using J = nlohmann::json;
using Code = vector<J>;
inline string id(bool full = false) {
    static mt19937_64 gen(random_device{}());
    string s;
    for (int i = 0; i < (full ? 32 : 20); ++i) {
        if (full && (i == 8 || i == 12 || i == 16 || i == 20))
            s += '-';
        s += "0123456789abcdef"[i == 12 ? 4 : i == 16 ? 8 : gen() % 16];
    }
    return s;
}
inline string esc(const string &s) {
    string t;
    for (char c : s)
        switch (c) {
        case '&':
            t += "&amp;";
            break;
        case '"':
            t += "&quot;";
            break;
        case '<':
            t += "&lt;";
            break;
        case '>':
            t += "&gt;";
            break;
        default:
            t += c;
        }
    return t;
}
inline string mut(string attr, string body = "") {
    return "<mutation xmlns=\"http://www.w3.org/1999/xhtml\"" + attr + ">" + body + "</mutation>";
}
inline J block(string op, J f = {}, J v = {}, J s = {}, string m = "") {
    return J{{"op", op}, {"f", f.is_null() ? J::object() : f}, {"v", v}, {"s", s}, {"m", m}};
}
inline J getv(string k) { return block("variables_get", {{"VAR", k}}); }
inline J setv(string k, J x) { return block("variables_set", {{"VAR", k}}, {{"VALUE", x}}); }
inline J op(string code, J x, J y, string type = "math_arithmetic") {
    return block(type, {{"OP", code}}, {{"A", x}, {"B", y}});
}
inline J cmp(string code, J x, J y) { return op(code, x, y, "logic_compare"); }
inline J neg(J x) { return block("logic_negate", {}, {{"BOOL", x}}); }
inline J choose(J cond, Code a, Code b = {}) {
    J slots = {{"DO0", a}};
    if (!b.empty())
        slots["ELSE"] = b;
    return block("controls_if", {}, {{"IF0", cond}}, slots, b.empty() ? "" : mut(" else=\"1\""));
}
inline J join(J a, J b) {
    return block("text_join", {}, {{"ADD0", a}, {"ADD1", b}}, {}, mut(" items=\"2\""));
}
inline J say(J a, J secs = 6) {
    return block("self_dialog", {{"type", "say"}}, {{"text", a}, {"time", secs}});
}
inline J item(string var, J ix, J val = nullptr) {
    J v = {{"VAR", block("lists_get", {{"VAR", var}})}, {"INDEX", ix}};
    if (!val.is_null())
        v["VALUE"] = val;
    return block(val.is_null() ? "lists_get_value" : "lists_replace", {{"TYPE", "first"}}, v);
}
struct Func {
    string name, key = id();
    vector<string> params;
    J define(Code body) const {
        J v;
        string args;
        for (size_t i = 0; i < params.size(); ++i) {
            string slot = "PARAMS" + to_string(i);
            args += "<arg name=\"" + slot + "\"></arg>";
            v[slot] = block("procedures_2_stable_parameter",
                            {{"param_name", params[i]}, {"param_default_value", ""}});
        }
        auto b =
            block("procedures_2_defnoreturn", {{"NAME", name}}, v, {{"STACK", body}}, mut("", args));
        b["key"] = key;
        return b;
    }
    J call(const Code &args, bool expr) const {
        if (args.size() != params.size())
            throw runtime_error("参数数量不符: " + name);
        J v;
        string m;
        for (size_t i = 0; i < args.size(); ++i) {
            v["ARG" + to_string(i)] = args[i];
            m += "<procedures_2_parameter_shadow name=\"" + esc(params[i]) +
                 "\" value=\"0\"></procedures_2_parameter_shadow>";
        }
        return block(expr ? "procedures_2_callreturn" : "procedures_2_callnoreturn", {{"NAME", name}}, v,
                     {}, mut(" name=\"" + esc(name) + "\" def_id=\"" + key + "\"", m));
    }
};
struct Project {
    J blocks = J::object(), edges = J::object(), vars = J::object(), order = J::array();
    set<string> names;
    int vis = 0;
    string var(string base, int size = 0, bool visible = false) {
        string n = base, k = id(true);
        int i = 1;
        while (!names.insert(n).second)
            n = base + "_" + to_string(++i);
        J val = 0;
        if (size)
            val = vector<int>(size, 0);
        vars[k] = {{"id", k},
                   {"type", size ? "list" : "any"},
                   {"is_global", true},
                   {"scale", 1},
                   {"visible", visible},
                   {"theme", "common"},
                   {"value", val},
                   {"name", n},
                   {"offset", {{"x", 0}, {"y", 0}}},
                   {"position", {{"x", -460}, {"y", 340 - 60 * vis}}}};
        if (visible)
            vis++;
        order.push_back(k);
        return k;
    }
    string emit(const J &b, string parent = "", string slot = "", bool stmt = false,
                bool shadow = false) {
        if (blocks.size() >= 15000)
            throw runtime_error("工程超过 15000 积木限制");
        string k = b.value("key", id()), kind = b.at("op");
        if (blocks.contains(k))
            throw runtime_error("重复积木 ID");
        if (!parent.empty()) {
            J link = {{"type", "next"}};
            if (!slot.empty())
                link = {{"type", "input"},
                        {"input_type", stmt ? "statement" : "value"},
                        {"input_name", slot}};
            edges.at(parent)[k] = link;
        }
        J obj = J::object();
        J &r = blocks[k];
        r = {{"type", kind},
             {"id", k},
             {"comment", nullptr},
             {"is_shadow", shadow},
             {"collapsed", nullptr},
             {"disabled", nullptr},
             {"deletable", !shadow},
             {"movable", true},
             {"editable", true},
             {"visible", "visible"},
             {"location", {0, 0}},
             {"shadows", obj},
             {"fields", b.at("f")},
             {"field_constraints", obj},
             {"field_extra_attr", obj},
             {"mutation", b.at("m")},
             {"is_output", !stmt && !slot.empty()},
             {"parent_id", parent.empty() ? J(nullptr) : J(parent)}};
        edges[k] = obj;
        if (kind == "math_number")
            r["field_constraints"]["NUM"] = {
                {"min", nullptr}, {"max", nullptr}, {"precision", 0}, {"mod", nullptr}};
        if (kind == "controller_shadow")
            r["field_constraints"]["NUM"] = {
                {"min", -180}, {"max", 180}, {"precision", 0}, {"mod", true}};
        if (kind == "default_value")
            r["field_extra_attr"]["TEXT"] = {{"has_been_edited", true}};
        for (auto &[n, x] : b.at("v").items()) {
            bool logic =
                kind == "logic_negate" || kind == "logic_operation" || n == "IF0" || n == "condition";
            bool list = n == "VAR" && kind.starts_with("lists_"), arg = n.starts_with("ARG"),
                 txt = n == "text" || n.starts_with("ADD") || x.is_string(), literal = !x.is_object();
            bool heading = kind == "self_point_towards" && n == "degrees";
            string typ = heading ? "controller_shadow"
                         : list  ? "lists_get"
                         : arg   ? "default_value"
                         : txt   ? "text"
                                 : "math_number",
                   key = list         ? "VAR"
                         : arg || txt ? "TEXT"
                                      : "NUM";
            string val = literal        ? (x.is_string() ? x.get<string>() : x.dump())
                         : list         ? x.at("f").at("VAR").get<string>()
                         : n == "INDEX" ? "1"
                                        : "0";
            string sub =
                literal ? emit(block(typ, {{key, val}}), k, n, false, true) : emit(x, k, n, false, list);
            string attr = literal || list ? " id=\"" + sub + "\"" : "",
                   extra = heading        ? " constraints=\"-180,180,0,true\""
                           : arg          ? " has_been_edited=\"true\""
                           : key == "NUM" ? " allow_text=\"true\""
                                          : "";
            r["shadows"][n] = logic ? ""
                                    : "<shadow type=\"" + typ + "\"" + attr + "><field name=\"" + key +
                                          "\"" + extra + ">" + esc(val) + "</field></shadow>";
        }
        for (auto &[n, body] : b.at("s").items()) {
            r["shadows"][n] = "";
            string prev = k;
            for (auto &part : body)
                prev = emit(part, prev, prev == k ? n : "", prev == k);
        }
        return k;
    }
    J build(string name, const Code &main, const Code &funcs) {
        auto prev = emit(block("start_on_click"));
        blocks[prev]["location"] = {16, 32};
        for (auto &x : main)
            prev = emit(x, prev);
        int col = 0;
        set<string> used;
        for (auto &x : funcs) {
            auto root = emit(x);
            blocks[root]["location"] = {620 + col++ * 740, 32};
            // User functions and synthesized helpers share the editor namespace.
            // Assign display names only after all procedure IDs are known.
            string base = blocks[root]["fields"].at("NAME");
            string unique = base;
            for (int suffix = 2; !used.insert(unique).second; ++suffix)
                unique = base + "_" + to_string(suffix);
            blocks[root]["fields"]["NAME"] = unique;
        }
        for (auto &[k, b] : blocks.items()) {
            if (b.at("type") == "procedures_2_callreturn" || b.at("type") == "procedures_2_callnoreturn") {
                string m = b.at("mutation");
                auto start = m.find("def_id=\"");
                if (start == string::npos)
                    throw runtime_error("函数调用缺少定义 ID");
                start += 8;
                auto id = m.substr(start, m.find('"', start) - start);
                if (!blocks.contains(id) || blocks.at(id).at("type") != "procedures_2_defnoreturn")
                    throw runtime_error("找不到函数调用目标");
                string actual = blocks.at(id).at("fields").at("NAME");
                string old = " name=\"" + esc(b.at("fields").at("NAME").get<string>()) + "\"";
                auto pos = m.find(old);
                if (pos == string::npos)
                    throw runtime_error("函数调用名称不一致");
                m.replace(pos, old.size(), " name=\"" + esc(actual) + "\"");
                b["mutation"] = m;
                b["fields"]["NAME"] = actual;
            }
            for (auto f : {"VAR", "valname"})
                if (b["fields"].contains(f) && !vars.contains(b["fields"][f].get<string>()))
                    throw runtime_error("未知变量 ID");
            for (auto &[to, edge] : edges.at(k).items())
                if (blocks.at(to)["parent_id"] != k)
                    throw runtime_error("积木连接异常");
        }
        string a = id(true), s = id(true), g = id(true), bot = id(true), bg = id(true);
        J d = J::parse(skeleton), obj = J::object(), zero = {{"x", 0}, {"y", 0}};
        d["project_name"] = name;
        d["variables"] = vars;
        d["variable_order"] = order;
        d["broadcasts"] = {{s, J::array({"Hi"})}};
        auto style = [&](string k, string n, string data) {
            return J{{"id", k}, {"name", n}, {"rotate_center", zero}, {"url", data}, {"pivot", zero}};
        };
        auto entity = [&](string k, string n, string skin) {
            return J{{"id", k},
                     {"name", n},
                     {"styles", J::array({skin})},
                     {"current_style_id", skin},
                     {"x", 0},
                     {"y", 0},
                     {"scale", 100},
                     {"rotation", 0},
                     {"rotation_type", 0},
                     {"draggable", false},
                     {"visible", true},
                     {"workspace_offset", {{"x", 24}, {"y", 24}}},
                     {"block_data_json", {{"blocks", obj}, {"connections", obj}, {"comments", obj}}}};
        };
        J scene = entity(s, "背景", bg), actor = entity(a, "Pixel", bot);
        scene.update(
            {{"screen_name", "屏幕"}, {"actors", J::array({a})}, {"group_order", J::array({g})}});
        actor.update({{"scene", s},
                      {"lock", false},
                      {"editable_in_tuition_mode", true},
                      {"user_change_r_c", false}});
        actor["block_data_json"] = {{"blocks", blocks}, {"connections", edges}, {"comments", obj}};
        J group = {{"id", g},
                   {"name", ""},
                   {"is_fold", false},
                   {"is_group", false},
                   {"actors", J::array({a})},
                   {"scene", s},
                   {"visible", true}};
        d["theatre"] = {{"scenes_order", J::array({s})},
                        {"scenes", {{s, scene}}},
                        {"actors", {{a, actor}}},
                        {"styles", {{bot, style(bot, "Pixel", robot)}, {bg, style(bg, "Grid", paper)}}},
                        {"groups", {{g, group}}},
                        {"videos", obj},
                        {"timer", obj}};
        return d;
    }
};
} // namespace bcm
