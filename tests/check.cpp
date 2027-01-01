// Read exported graphs back from disk using only the serialized edges and fields.
// This is a small test oracle for the examples, NOT the official editor runtime.
#include "json.hpp"
#include "catalog.hpp"
#include <fstream>
#include <filesystem>
#include <iostream>
#include <string>
#include <vector>
#include <map>
#include <cmath>
#include <set>
#include <charconv>
using namespace std;
using J = nlohmann::json;
static string text(J v) {
    if (v.is_string())
        return v.get<string>();
    if (v.is_number() && abs(v.get<double>()) < 9e15 && trunc(v.get<double>()) == v.get<double>())
        return to_string(v.get<long long>());
    return v.dump();
}
static double num(const J &v) {
    return v.is_boolean()  ? (v.get<bool>() ? 1 : 0)
           : v.is_number() ? v.get<double>()
                           : stod(v.get<string>());
}
static void ensure(bool ok, string what) {
    if (!ok)
        throw runtime_error(what);
}
struct Return {
    J value;
};
struct Break {};
struct Stop {};
struct MotionDone {};
struct Check {
    J b, vars;
    map<string, map<string, string>> ports;
    map<string, J> params;
    map<string, string> names;
    vector<string> stamps;
    int heading = 0, px = 0, py = 0;
    vector<pair<int, int>> centers;
    int asks = 0;
    int frame = -1;
    string start, display;
    int budget = 200000, moves = 0, rotates = 0, answer = 0;
    vector<int> inputs = {12, 30};
    Check(string path) {
        ifstream f(filesystem::u8path(path), ios::binary);
        J p;
        f >> p;
        auto &t = p.at("theatre");
        auto &a = t.at("actors").begin().value();
        auto &g = a.at("block_data_json");
        b = g.at("blocks");
        for (auto &[k, x] : p.at("variables").items()) {
            vars[k] = x.at("value");
            names[x.at("name").get<string>()] = k;
        }
        for (auto &[k, links] : g.at("connections").items()) {
            ensure(b.contains(k), "unknown parent");
            for (auto &[to, edge] : links.items()) {
                string port = edge.value("input_name", string("next"));
                ensure(!ports[k].contains(port), "duplicate port");
                ports[k][port] = to;
                ensure(b.at(to).at("parent_id") == k, "invalid edge");
            }
        }
        set<string> seen;
        vector<pair<string,string>> stack;
        for (auto &[k, block] : b.items()) {
            ensure(k == block.at("id").get<string>(), "id mismatch");
            if (block.at("parent_id").is_null()) {
                stack.emplace_back(k, k);
                if (block.at("type") == "start_on_click") {
                    ensure(start.empty(), "two entries");
                    start = k;
                } else
                    ensure(block.at("type") == "procedures_2_defnoreturn", "dangling root");
            }
        }
        map<string, string> scope;
        while (!stack.empty()) {
            auto [k, root] = stack.back();
            stack.pop_back();
            ensure(seen.insert(k).second, "cycle");
            scope[k] = root;
            for (auto &[slot, to] : ports[k])
                stack.emplace_back(to, root);
        }
        ensure(!start.empty() && seen.size() == b.size(), "missing start or orphan");
        // Check even unexecuted routes, in particular the renamed and shared
        // procedures of the combined suite.
        set<string> procedures;
        map<string, set<string>> parameters;
        for (auto &[k, block] : b.items()) {
            string kind = block.at("type");
            if (kind == "procedures_2_defnoreturn") {
                ensure(procedures.insert(block.at("fields").at("NAME").get<string>()).second,
                       "duplicate function name");
                auto &formals = parameters[k];
                for (int i = 0; ports[k].contains("PARAMS" + to_string(i)); ++i) {
                    auto &param = b.at(ports[k].at("PARAMS" + to_string(i)));
                    ensure(param.at("type") == "procedures_2_stable_parameter" &&
                               formals.insert(param.at("fields").at("param_name").get<string>()).second,
                           "bad formal parameter");
                }
                ensure(formals.size() + ports[k].count("STACK") == ports[k].size(),
                       "noncontiguous parameter list");
            } else if (kind == "procedures_2_callreturn" || kind == "procedures_2_callnoreturn") {
                auto d = binding(k);
                auto &def = ports[d];
                int i = 0;
                for (; def.contains("PARAMS" + to_string(i)); ++i)
                    ensure(ports[k].contains("ARG" + to_string(i)), "missing call argument");
                ensure(i + ports[k].count("next") == ports[k].size(), "unexpected call argument");
            }
        }
        for (auto &[k, x] : b.items())
            if (x.at("type") == "procedures_2_parameter") {
                auto n = x.at("fields").at("param_name").get<string>();
                ensure(parameters[scope.at(k)].contains(n), "unbound function parameter: " + n);
            }
    }
    string binding(const string &k) const {
        string m = b.at(k).at("mutation");
        auto pos = m.find("def_id=\"");
        ensure(pos != string::npos, "def_id");
        pos += 8;
        string d = m.substr(pos, m.find('"', pos) - pos);
        ensure(b.at(d).at("type") == "procedures_2_defnoreturn" &&
                   b.at(d).at("fields").at("NAME") == b.at(k).at("fields").at("NAME"),
               "wrong function binding");
        return d;
    }
    J call(string k) {
        auto d = binding(k);
        map<string, J> args;
        auto saved = params;
        for (int i = 0; ports[d].count("PARAMS" + to_string(i)); ++i) {
            auto a = ports[d].at("PARAMS" + to_string(i));
            string n = b.at(a).at("fields").at("param_name");
            args[n] = value(ports[k].at("ARG" + to_string(i)));
        }
        params = args;
        J r = 0;
        try {
            run(ports[d]["STACK"]);
        } catch (Return ret) {
            r = ret.value;
        }
        params = saved;
        return r;
    }
    J value(string k) {
        ensure(--budget > 0, "expression budget");
        const auto &x = b.at(k);
        string t = x.at("type");
        auto &f = x.at("fields");
        auto v = [&](string slot) { return value(ports.at(k).at(slot)); };
        if (t == "math_number" || t == "controller_shadow")
            return stod(f.at("NUM").get<string>());
        if (t == "default_value")
            return stod(f.at("TEXT").get<string>());
        if (t == "text")
            return f.at("TEXT");
        if (t == "variables_get")
            return vars.at(f.at("VAR").get<string>());
        if (t == "lists_get_value")
            return vars.at(list(k)).at(int(num(v("INDEX"))) - 1);
        if (t == "procedures_2_parameter")
            return params.at(f.at("param_name").get<string>());
        if (t == "procedures_2_callreturn")
            return call(k);
        if (t == "text_join")
            return text(v("ADD0")) + text(v("ADD1"));
        if (t == "logic_negate")
            return !num(v("BOOL"));
        if (t == "get_answer")
            return answer;
        if (t == "check_key" && frame >= 0) {
            ensure(f.at("key_event_type") == "down", "wrong key event");
            int key = stoi(f.at("key").get<string>());
            if (key == 32) return frame == 0 || frame == 4 || frame == 70 || frame == 180;
            if (key == 68) return frame < 60;
            if (key == 65) return frame >= 60 && frame < 180;
            if (key == 39) return frame >= 180 && frame < 195;
            if (key == 37) return frame >= 195;
            throw runtime_error("unexpected key");
        }
        if (t == "math_round") {
            double a = num(v("NUM"));
            return f.at("OP") == "ROUNDUP" ? ceil(a) : floor(a);
        }
        if (t == "math_single") {
            double a = num(v("NUM"));
            if (f.at("OP") == "ROOT")
                return sqrt(a);
            if (f.at("OP") == "ABS")
                return abs(a);
        }
        if (t == "math_modulo")
            return fmod(num(v("DIVIDEND")), num(v("DIVISOR")));
        if (t == "math_arithmetic" || t == "logic_compare" || t == "logic_operation") {
            string op = f.at("OP");
            auto va = v("A"), vb = v("B");
            if ((va.is_string() || vb.is_string()) && (op == "EQ" || op == "NEQ"))
                return (op == "EQ") == (text(va) == text(vb));
            double a = num(va), c = num(vb);
            if (op == "ADD")
                return a + c;
            if (op == "MINUS")
                return a - c;
            if (op == "MULTIPLY")
                return a * c;
            if (op == "DIVIDE")
                return a / c;
            if (op == "POWER")
                return pow(a, c);
            if (op == "GT")
                return a > c;
            if (op == "LT")
                return a < c;
            if (op == "GTE")
                return a >= c;
            if (op == "LTE")
                return a <= c;
            if (op == "NEQ")
                return a != c;
            if (op == "EQ")
                return a == c;
            if (op == "AND")
                return a && c;
            if (op == "OR")
                return a || c;
        }
        throw runtime_error("unsupported reporter " + t);
    }
    string list(string k) { return b.at(ports.at(k).at("VAR")).at("fields").at("VAR"); }
    void run(string k) {
        while (!k.empty()) {
            ensure(--budget > 0, "statement budget");
            const auto &x = b.at(k);
            string t = x.at("type");
            auto &f = x.at("fields");
            auto &e = ports[k];
            auto v = [&](string slot) { return value(e.at(slot)); };
            if (t == "variables_set")
                vars.at(f.at("VAR").get<string>()) = v("VALUE");
            else if (t == "lists_replace")
                vars.at(list(k)).at(int(num(v("INDEX"))) - 1) = v("VALUE");
            else if (t == "controls_if")
                run(e[num(v("IF0")) ? "DO0" : "ELSE"]);
            else if (t == "break")
                throw Break{};
            else if (t == "stop" && f.at("scope") == "0")
                throw Stop{};
            else if (t == "procedures_2_callnoreturn")
                call(k);
            else if (t == "procedures_2_return_value")
                throw Return{v("VALUE")};
            else if (t == "repeat_n_times") {
                int count = int(num(v("times")));
                try {
                    for (int i = 0; i < count; i++) {
                        ensure(--budget > 0, "repeat budget");
                        run(e["DO"]);
                    }
                } catch (Break &) {
                }
            } else if (t == "repeat_forever_until" || t == "repeat_forever") {
                try {
                    while (t == "repeat_forever" || !num(v("condition"))) {
                        ensure(--budget > 0, "loop budget");
                        run(e["DO"]);
                    }
                } catch (Break &) {
                }
            } else if (t == "self_dialog")
                display = text(v("text"));
            else if (t == "self_point_towards")
                heading = int(num(v("degrees")));
            else if (t == "self_move_to") {
                px = 480 + int(num(v("x")));
                py = 360 - int(num(v("y")));
            } else if (t == "stamp") {
                ensure(heading % 360 == 0, "tilted text: " + text(v("text")) + " at " +
                                               to_string(heading % 360) + " degrees");
                centers.emplace_back(px, py);
                stamps.push_back(text(v("text")));
            } else if (t == "self_set_pen_color" || t == "set_scale") {
            } else if (t == "self_ask") {
                ++asks;
                answer = inputs.at(0);
                inputs.erase(inputs.begin());
            } else if (t == "self_go_forward") {
                ensure(num(v("steps")) == 4 * (++moves), "spiral distance");
            } else if (t == "self_rotate") {
                ensure(num(v("degrees")) == 91, "spiral turn");
                heading += 91;
                rotates++;
            } else if (t == "wait" && frame >= 0) {
                ensure(abs(num(v("time")) - 0.03) < 1e-8, "wrong frame delay");
                // Independent closed-form trajectory. The Space press on frame
                // four must not reset the velocity while the actor is airborne.
                int x = frame < 60 ? min(400, 8 * (frame + 1)) :
                        frame < 180 ? max(-400, 400 - 8 * (frame - 59)) :
                        frame < 195 ? -400 + 8 * (frame - 179) : -280 - 8 * (frame - 194);
                int age = frame + 1 - (frame >= 180 ? 180 : frame >= 70 ? 70 : 0);
                int y = -180 + max(0, age * (35 - age) / 2);
                ensure(px == x + 480 && py == 360 - y, "position mismatch at frame " + to_string(frame));
                if (++frame == 200)
                    throw MotionDone{};
            } else if (t != "clear_drawing" && t != "self_set_pen_size" && t != "self_pen_down" &&
                       t != "self_pen_up" && t != "wait")
                throw runtime_error("unsupported statement " + t);
            k = e["next"];
        }
    }
    J &named(string n) { return vars.at(names.at(n)); }
    void diagnostic(int mode, const string &expected, bool exact) const {
        Check test = *this;
        test.inputs = {mode};
        test.named("运行时错误") = "stale error";
        bool stopped = false;
        try {
            test.run(test.ports.at(test.start).at("next"));
        } catch (Stop &) {
            stopped = true;
        }
        cout << mode << " -> " << test.display << endl;
        ensure(test.asks == 1 && stopped == (mode != 0), "incorrect diagnostic control flow");
        ensure(test.named("运行时错误") == (stopped ? test.display : ""), "stale or missing error");
        ensure(exact || mode == 0 ? test.display == expected
                                 : test.display.starts_with("UB " + to_string(mode + 15) + ":") &&
                                       test.display.ends_with(expected),
               "incorrect diagnostic");
    }
    void runSuite(bool mutate, int offset = -1) {
        const bool page = offset >= 0;
        auto &log = named("测试记录");
        int count = int(log.size());
        int startIndex = page ? offset : 0;
        ensure(count >= 1 && startIndex + count <= int(board::catalog.size()), "bad suite range");
        ensure(!page ? count == int(board::catalog.size()) : count <= board::pageLimit, "suite count");
        ensure(named("测试名称").size() == count && named("预期输出").size() == count, "table size");
        for (int i = 0; i < count; ++i) {
            auto &row = board::catalog.at(startIndex + i);
            ensure(named("测试名称").at(i) == row.source && named("预期输出").at(i) == row.expected,
                   "wrong test or answer at " + to_string(startIndex + i + 1));
        }
        if (page)
            ensure(b.size() <= (count == 1 ? board::pageCeiling : board::pageTarget), "page block budget");
        const bool spiral = startIndex == 0;
        const int fault = page ? 0 : 1;
        budget = 3000000;
        moves = 0;
        rotates = 0;
        stamps.clear();
        display.clear();
        centers.clear();
        heading = mutate ? 137 : 0;
        if (mutate && page) {
            named("预期输出").at(0) = "BAD_TARGET";
        } else if (mutate) {
            int changed = 0;
            for (auto &[k, x] : b.items()) {
                if (x.at("type") != "procedures_2_defnoreturn" ||
                    x.at("fields").at("NAME") != "T2_twice")
                    continue;
                auto r = ports.at(k).at("STACK");
                auto mul = ports.at(r).at("VALUE");
                auto &n = b.at(ports.at(mul).at("B")).at("fields").at("NUM");
                ensure(n == "2", "unexpected test mutation target");
                n = "3";
                ++changed;
            }
            ensure(changed == 1, "expected one mutation target");
        }
        run(ports.at(start).at("next"));
        ensure(named("当前测试") == "完成", "incomplete suite");
        ensure(b.size() <= 15000 && num(named("测试序号")) == count, "suite limit or index");
        ensure(asks == 0 && moves == (spiral ? 80 : 0) && rotates == moves, "bad automated I/O or spiral");
        ensure(num(named("失败数")) == int(mutate) && num(named("已通过")) == count - int(mutate),
               "counters: " + display);
        ensure(stamps.size() == count + 1, "missing visual result");
        for (int i = 0; i < count; i++) {
            string entry = text(log.at(i));
            bool bad = mutate && i == fault;
            string title = text(named("测试名称").at(i));
            string expected = text(named("预期输出").at(i));
            string failure = page ? title + " FAIL: " + board::catalog.at(startIndex + i).expected +
                                        " / BAD_TARGET" : "twice FAIL: 45 / 30";
            ensure(entry == (bad ? failure : title + " OK: " + expected),
                   "result: " + entry);
            ensure(stamps.at(i) == (bad ? "X" : "OK"), "bad status stamp");
            int rows = (count + 1) / 2, height = 528 / rows;
            auto center = page ? make_pair(board::pageStatusX, board::pageY(i)) :
                          make_pair(i < rows ? 434 : 890, 122 + height / 2 + (i % rows) * height);
            ensure(centers.at(i) == center,
                   "status outside its cell");
            if (!mutate)
                cout << entry << endl;
        }
        ensure(text(named("失败项目")) ==
               (mutate ? board::catalog.at(startIndex + fault).source + " " : ""), "failure list mismatch");
        string summary = "通过 " + to_string(count - int(mutate)) + " / " + to_string(count);
        ensure(stamps.back() == summary && display.empty(), "summary mismatch or bubble covering board");
        ensure(centers.back() == make_pair(806, 52), "summary outside header");
        ensure(px == 924 && py == 693, "actor not parked in footer");
        if (mutate && !page)
            ensure(text(log.at(1)) == "twice FAIL: 45 / 30", "false positive");
        cout << summary << " | " << stamps.size() << " horizontal stamps, no bubble" << endl;
    }
};
static void verifyPages(const filesystem::path &dir) {
    int count = 0, pages = 0, peak = 0;
    for (auto &file : filesystem::directory_iterator(dir))
        if (file.path().extension() == ".bcm4")
            pages++;
    ensure(pages >= 1 && pages <= int(board::catalog.size()), "invalid page count");
    for (int i = 1; i <= pages; ++i) {
        auto file = dir / ("page-" + string(i < 10 ? "0" : "") + to_string(i) + ".bcm4");
        ensure(filesystem::is_regular_file(file), "missing page " + to_string(i));
        auto path = file.u8string();
        Check c(string(path.begin(), path.end()));
        c.runSuite(false, count);
        c.runSuite(true, count);
        count += int(c.named("测试记录").size());
        peak = max(peak, int(c.b.size()));
    }
    ensure(count == int(board::catalog.size()), "incomplete pages");
    cout << count << " cases; " << pages << " pages; " << pages << " injected failures detected; peak "
         << peak << " blocks" << endl;
}
int wmain(int argc, wchar_t **argv) {
    try {
        if (argc == 3 && wstring(argv[1]) == L"--pages") {
            verifyPages(argv[2]);
            return 0;
        }
        if (argc < 2)
            throw runtime_error("check_graph project.bcm4 [--stdout | --input integer ...]");
        for (int i = 1; i < argc; ++i) {
            auto u = filesystem::path(argv[i]).u8string();
            string spec(u.begin(), u.end());
            auto sep = spec.find(".bcm4=");
            if (sep != string::npos)
                sep += 5;
            string file = spec.substr(0, sep);
            Check c(file);
            if (argc == 3 && wstring(argv[2]) == L"--jump-demo") {
                c.frame = 0;
                try {
                    c.run(c.ports.at(c.start).at("next"));
                } catch (MotionDone &) {
                    cout << "200 frames OK: movement, limits, jump, landing and air jump rejection" << endl;
                    return 0;
                }
                throw runtime_error("jump loop exited early");
            }
            bool manual = argc >= 3 && wstring(argv[2]) == L"--input";
            if (manual) {
                c.inputs.clear();
                for (int j = 3; j < argc; ++j) {
                    auto s = filesystem::path(argv[j]).u8string();
                    string arg(s.begin(), s.end());
                    int value = 0;
                    auto last = arg.data() + arg.size();
                    auto [ptr, ec] = from_chars(arg.data(), last, value);
                    ensure(ec == errc() && ptr == last, "expected a signed integer input");
                    c.inputs.push_back(value);
                }
            }
            if (argc == 3 && wstring(argv[2]) == L"--assert-demo") {
                c.diagnostic(0, "42", true);
                c.diagnostic(1, "assert assert_demo.cpp:6:5 divide: divisor != 0", true);
                c.diagnostic(2, "abort 12:20 主动终止", true);
                return 0;
            }
            if (argc == 3 && wstring(argv[2]) == L"--callback-demo") {
                vector<string> expected = {"42", "UB 14:18 空函数指针调用",
                                           "UB 14:18 无效函数指针或签名不匹配"};
                for (int i = 0; i < int(expected.size()); ++i)
                    c.diagnostic(i, expected[i], true);
                return 0;
            }
            if (argc == 3 && wstring(argv[2]) == L"--ub-demo") {
                vector<string> reasons = {"42",
                                          "整数除零或取模零",
                                          "数组下标越界",
                                          "有符号整数溢出",
                                          "空指针解引用",
                                          "堆越界或释放后访问",
                                          "堆越界或释放后访问",
                                          "释放地址无效或重复释放",
                                          "有符号除法溢出",
                                          "移位计数超出范围",
                                          "负数左移",
                                          "有符号左移溢出",
                                          "abs 结果溢出",
                                          "abs 结果溢出"};
                for (int i = 0; i < int(reasons.size()); ++i)
                    c.diagnostic(i, reasons[i], false);
                return 0;
            }
            if (argc == 3 && wstring(argv[2]) == L"--suite") {
                c.runSuite(false);
                c.runSuite(true);
                return 0;
            }
            try {
                c.run(c.ports[c.start]["next"]);
            } catch (Stop &) {
                cerr << "STOP " << c.display << endl;
                return 2;
            }
            while (!c.display.empty() && c.display.back() == '\n')
                c.display.pop_back();
            if (c.moves || c.rotates)
                c.display = to_string(c.moves) + "/" + to_string(c.rotates);
            if (manual || (argc == 3 && wstring(argv[2]) == L"--stdout")) {
                cout << c.display;
                return 0;
            }
            cout << file << " " << c.b.size() << " blocks -> " << c.display << endl;
            if (sep != string::npos)
                ensure(spec.substr(sep + 1) == c.display, "output mismatch");
        }
    } catch (Stop &) {
        cerr << "FAIL unexpected stop\n";
        return 1;
    } catch (const exception &e) {
        cerr << "FAIL " << e.what() << "\n";
        return 1;
    }
    return 0;
}
