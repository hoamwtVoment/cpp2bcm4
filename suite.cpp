// Combine the exported Kitten 4 graphs. No call to the compiler, native reference
// programs, browser or network occurs when the resulting project is played.
#include "bcm4.hpp"
#include "dashboard.hpp"
#include <iostream>
#include <filesystem>
#include <algorithm>
namespace fs = std::filesystem;
using namespace bcm;
using board::Row;
static void require(bool ok, const string &s) {
    if (!ok)
        throw runtime_error(s);
}
static J moveTo(J x, J y) { return block("self_move_to", {}, {{"x", x}, {"y", y}}); }
static J go(int x, int y) { return moveTo(x - 480, 360 - y); }
// Kitten stamps text using the actor's heading, not the stage axes.
static J horizontal() { return block("self_point_towards", {}, {{"degrees", 0}}); }
static J color(string s) { return block("self_set_pen_color", {{"color", s}}); }
static J stamp(J s, int size) {
    return block("stamp", {{"align", "center"}}, {{"text", s}, {"size", size}});
}
static J increment(string k) { return setv(k, op("ADD", getv(k), 1)); }
static J combined(J a, J b) { return op("AND", a, b, "logic_operation"); }
const string green = "#00745e", red = "#c72040";
struct Suite {
    int page, offset;
    vector<Row> cases;
    Suite(int number = 0, int first = 0, int end = int(board::catalog.size()))
        : page(number), offset(first),
          cases(board::catalog.begin() + first, board::catalog.begin() + end) {}
    Project p;
    int total = int(cases.size());
    string passed = p.var("已通过"), failed = p.var("失败数"), actual = p.var("实测值"),
           running = p.var("当前测试"), log = p.var("测试记录", total), bad = p.var("失败项目"),
           moves = p.var("移动次数"), rot = p.var("旋转次数"), wrong = p.var("画笔差错"),
           input = p.var("输入样本"), index = p.var("测试序号"),
           titles = p.var("测试名称", total), expected = p.var("预期输出", total);
    Func locate{"定位结果格"}, beginTest{"开始单项"}, report{"核对并记录"};
    Code main, defs;
    map<string, pair<string, string>> known;
    map<string, string> scratch;
    string ram;
    // Decode each connected stack back to the writer's block model. Function IDs
    // are retained; names receive a namespace to isolate otherwise identical tests.
    struct Source {
        Suite &s;
        J graph;
        string prefix, entry, test;
        map<string, string> fn;
        map<string, string> remap;
        map<string, string> var;
        set<string> seen;
        vector<string> roots;
        int answers = 0, asks = 0, dialogs = 0;
        Source(Suite &suite, fs::path path, int index) : s(suite) {
            prefix = "T" + to_string(s.offset + index + 1) + "_";
            test = s.cases.at(index).source;
            ifstream stream(path, ios::binary);
            J project;
            stream >> project;
            auto &actors = project.at("theatre").at("actors");
            require(actors.size() == 1, "expected one actor");
            graph = actors.begin().value().at("block_data_json");
            for (auto &[k, obj] : project.at("variables").items()) {
                string n = obj.at("name");
                auto val = obj.at("value");
                // Programs run serially. RAM is reinitialised by each compiled
                // program before use. All ordinary variables and VFS data stay private.
                if (n == "RAM") {
                    if (s.ram.empty())
                        s.ram = s.p.var("RAM", 1);
                    var[k] = s.ram;
                    auto &bytes = s.p.vars.at(s.ram)["value"];
                    if (bytes.size() < val.size())
                        bytes = val;
                } else if (obj.at("type") == "any" && val == 0 &&
                           (n == "RAM_val" || n == "RAM_word" || n == "memset_i" ||
                            n == "memcpy_i" || n == "memmove_i")) {
                    // The serial RAM helpers overwrite their scratch variables
                    // on every call. No addresses or ordinary locals are shared.
                    if (!s.scratch.contains(n))
                        s.scratch[n] = s.p.var(n);
                    var[k] = s.scratch.at(n);
                } else {
                    string id = s.p.var(prefix + n, obj.at("type") == "list" ? 1 : 0);
                    s.p.vars.at(id)["value"] = val;
                    var[k] = id;
                }
            }
            for (auto &[k, x] : graph.at("blocks").items())
                if (x.at("parent_id").is_null()) {
                    if (x.at("type") == "start_on_click") {
                        require(entry.empty(), "multiple entries");
                        entry = k;
                    } else {
                        require(x.at("type") == "procedures_2_defnoreturn", "unexpected top block");
                        string old = x.at("fields").at("NAME");
                        require(!fn.contains(old), "duplicate procedure " + old);
                        fn[old] = prefix + old;
                        roots.push_back(k);
                    }
                }
            require(!entry.empty(), "missing start: " + test);
        }
        string next(string k) {
            for (auto &[to, link] : graph.at("connections").at(k).items())
                if (link.at("type") == "next")
                    return to;
            return "";
        }
        J decode(string k) {
            require(seen.insert(k).second, "cyclic or shared input");
            auto &orig = graph.at("blocks").at(k);
            string t = orig.at("type"), m = orig.at("mutation");
            J f = orig.at("fields"), v, slots;
            if (t == "math_number" && orig.at("is_shadow"))
                return J::parse(f.at("NUM").get<string>());
            if (t == "text" && orig.at("is_shadow"))
                return f.at("TEXT");
            if (t == "default_value" && orig.at("is_shadow"))
                return f.at("TEXT");
            for (auto key : {"VAR", "valname"})
                if (f.contains(key))
                    f[key] = var.at(f.at(key).get<string>());
            if (t == "procedures_2_defnoreturn" || t.starts_with("procedures_2_call")) {
                string old = f.at("NAME");
                f["NAME"] = fn.at(old);
                if (t.starts_with("procedures_2_call")) {
                    auto token = " name=\"" + esc(old) + "\"";
                    auto pos = m.find(token);
                    require(pos != string::npos, "procedure binding");
                    m.replace(pos, token.size(), " name=\"" + esc(fn.at(old)) + "\"");
                    if (remap.contains(old)) {
                        auto start = m.find("def_id=\"");
                        require(start != string::npos, "missing function ID");
                        start += 8;
                        auto end = m.find('"', start);
                        require(end != string::npos, "invalid function ID");
                        m.replace(start, end - start, remap.at(old));
                    }
                }
            }
            for (auto &[child, link] : graph.at("connections").at(k).items()) {
                if (link.at("type") != "input")
                    continue;
                string name = link.at("input_name");
                if (link.at("input_type") == "statement")
                    slots[name] = chain(child);
                else
                    v[name] = decode(child);
            }
            if (t == "get_answer") {
                ++answers;
                return getv(s.input);
            }
            auto b = block(t, f, v, slots, m);
            if (t == "procedures_2_defnoreturn")
                b["key"] = k;
            return b;
        }
        Code chain(string k) {
            Code result;
            while (!k.empty()) {
                J x = decode(k);
                string t = x.at("op");
                if (t == "self_ask") {
                    require(test == "calc" && asks < 2, "unexpected interactive input");
                    x = setv(s.input, asks++ == 0 ? 12 : 30);
                } else if (t == "self_dialog" && next(k).empty() && x.at("v").at("time") == 6) {
                    ++dialogs;
                    x = setv(s.actual, x.at("v").at("text"));
                } else if (t == "self_go_forward" || t == "self_rotate") {
                    require(test == "spiral", "unknown graphics fixture");
                    bool move = t == "self_go_forward";
                    result.push_back(increment(move ? s.moves : s.rot));
                    J val = x.at("v").at(move ? "steps" : "degrees"),
                      expected = move ? op("MULTIPLY", getv(s.moves), 4) : J(91);
                    result.push_back(choose(cmp("NEQ", val, expected), {increment(s.wrong)}));
                }
                result.push_back(x);
                k = next(k);
            }
            return result;
        }
        Code load() {
            // Decode leaf helpers first. Keep modified bodies distinct: name
            // alone is never enough to decide if two procedures are equal.
            vector<string> rest;
            for (auto &root : roots) {
                string old = graph.at("blocks").at(root).at("fields").at("NAME");
                if (!(old.starts_with("RAM_read_") || old.starts_with("RAM_write_") ||
                      old == "C_memset" || old == "C_memmove" || old == "C_memcpy")) {
                    rest.push_back(root);
                    continue;
                }
                J def = decode(root);
                auto normalized = def;
                normalized.erase("key");
                normalized["f"]["NAME"] = old;
                auto [it, fresh] = s.known.try_emplace(normalized.dump(), root, fn.at(old));
                if (fresh)
                    s.defs.push_back(std::move(def));
                else {
                    remap[old] = it->second.first;
                    fn[old] = it->second.second;
                }
            }
            for (auto &root : rest)
                s.defs.push_back(decode(root));
            seen.insert(entry);
            Code program = chain(next(entry));
            require(seen.size() == graph.at("blocks").size(), "unreachable input in " + test);
            require(dialogs == (test == "spiral" ? 0 : 1), "wrong output count " + test);
            require(answers == asks && asks == (test == "calc" ? 2 : 0), "input mismatch");
            return program;
        }
    };
    // Only the runner is shared: each source still has a separate executable
    // stack. Store the *expected* strings in a list; actual is written only by
    // the decoded program (or by the observed pen counts for spiral).
    void runner() {
        for (int i = 0; i < total; ++i) {
            p.vars.at(titles)["value"][i] = cases[i].source;
            p.vars.at(expected)["value"][i] = cases[i].expected;
        }
        const int rows = board::rows(total);
        J zeroBased = op("MINUS", getv(index), 1);
        J col = block("math_round", {{"OP", "ROUNDDOWN"}},
                      {{"NUM", op("DIVIDE", zeroBased, rows)}});
        J row = block("math_modulo", {}, {{"DIVIDEND", zeroBased}, {"DIVISOR", rows}});
        J x = op("ADD", board::x(0, total) + board::statusCenter - 480,
                 op("MULTIPLY", col, board::columnWidth));
        J y = op("MINUS", 360 - board::y(0, total), op("MULTIPLY", row, board::dy(total)));
        if (page) {
            x = board::pageStatusX - 480;
            y = op("MINUS", 360 - board::pageY(0),
                   op("MULTIPLY", zeroBased, board::pageY(1) - board::pageY(0)));
        }
        defs.push_back(locate.define({moveTo(x, y)}));
        defs.push_back(beginTest.define({increment(index), setv(running, item(titles, getv(index))),
                                         setv(actual, "--"), setv(wrong, 0), locate.call({}, false)}));
        J target = item(expected, getv(index));
        J ok = combined(cmp("EQ", join(":", getv(actual)), join(":", target)),
                        cmp("EQ", getv(wrong), 0));
        J prefix = getv(running);
        Code yes = {increment(passed),
                    item(log, getv(index), join(prefix, join(" OK: ", getv(actual)))),
                    color(green), stamp("OK", page ? 24 : 15)};
        Code no = {increment(failed), setv(bad, join(getv(bad), join(prefix, " "))),
                   item(log, getv(index),
                        join(prefix, join(" FAIL: ", join(getv(actual), join(" / ", target))))),
                   color(red), stamp("X", page ? 24 : 16)};
        defs.push_back(report.define({horizontal(), locate.call({}, false), choose(ok, yes, no),
                                      block("wait", {}, {{"time", 0.04}})}));
        // Reset the whole log on every click, including not-yet-run rows.
        Code reset = {increment(index),
                      item(log, getv(index), join(item(titles, getv(index)), " ..."))};
        main.push_back(setv(index, 0));
        main.push_back(block("repeat_n_times", {}, {{"times", total}}, {{"DO", reset}}));
        main.push_back(setv(index, 0));
    }
    void includeTest(fs::path dir, int i) {
        auto &row = cases.at(i);
        Source src(*this, dir / (row.source + ".bcm4"), i);
        Code body = src.load();
        Func test{"run_" + row.source};
        if (row.source == "spiral") {
            main.push_back(setv(moves, 0));
            main.push_back(setv(rot, 0));
            main.push_back(color("#008f80"));
            body.push_back(block("self_pen_up"));
            body.push_back(block("clear_drawing"));
            body.push_back(setv(actual, join(getv(moves), join("/", getv(rot)))));
        }
        defs.push_back(test.define(body));
        main.push_back(beginTest.call({}, false));
        main.push_back(test.call({}, false));
        main.push_back(report.call({}, false));
    }
    J build(fs::path dir, fs::path preview) {
        set<string> required;
        for (auto &r : board::catalog)
            required.insert(r.source);
        for (auto &f : fs::directory_iterator(dir))
            if (f.path().extension() == ".bcm4")
                require(required.contains(f.path().stem().string()),
                        "unregistered case: " + f.path().filename().string());
        main = {block("self_pen_up"),   horizontal(),
                block("clear_drawing"), block("set_scale", {}, {{"scale", 30}}),
                setv(passed, 0),        setv(failed, 0),
                setv(bad, ""),          setv(running, "准备")};
        runner();
        for (int i = 0; i < total; ++i)
            includeTest(dir, i);
        J summary = join("通过 ", join(getv(passed), " / " + to_string(total)));
        main.push_back(setv(running, "完成"));
        main.push_back(horizontal());
        main.push_back(go(806, 52));
        main.push_back(choose(cmp("EQ", getv(failed), 0), {color(green)}, {color(red)}));
        main.push_back(stamp(summary, 25));
        main.push_back(go(924, 693));
        int col = 0;
        J project = p.build(page ? "轻量自测 " + to_string(page) : "编译器一键自测", main, defs);
        auto &t = project["theatre"];
        auto &scene = t["scenes"].begin().value();
        auto &style = t["styles"].at(scene.at("current_style_id").get<string>());
        style["name"] = "测试面板";
        style["url"] = board::make(cases, preview, page, offset);
        auto &actor = t["actors"].begin().value();
        actor["scale"] = 30;
        actor["x"] = 444;
        actor["y"] = -333;
        auto &all = actor["block_data_json"]["blocks"];
        for (auto &[k, x] : all.items()) {
            if (x.at("type") == "procedures_2_defnoreturn") {
                int columns = page ? 5 : 12;
                x["location"] = {1100 + (col % columns) * 1700, 32 + (col / columns) * 6500};
                ++col;
            }
        }
        return project;
    }
};
static void writeFile(const fs::path &dest, const string &data) {
    ofstream f(dest, ios::binary);
    f.exceptions(ios::badbit | ios::failbit);
    f << data;
    f.close();
}
// Plan from the individual graphs instead of first building the merged project:
// --split must keep working even if the entire suite no longer fits in one actor.
static void splitSuite(fs::path dir, fs::path dest) {
    using namespace board;
    require(!fs::exists(dest), "choose a new output directory");
    vector<int> sizes;
    for (const auto &r : catalog) {
        ifstream src(dir / (r.source + ".bcm4"), ios::binary);
        require(bool(src), "missing example: " + r.source);
        J project;
        src >> project;
        auto &actors = project.at("theatre").at("actors");
        require(actors.size() == 1, "one actor required");
        sizes.push_back(int(actors.begin().value().at("block_data_json").at("blocks").size()));
    }
    require(fs::create_directory(dest), "cannot create output folder");
    string guide = "\xef\xbb\xbf轻量分卷自测  |  " + to_string(catalog.size()) +
                   " 项\r\n每次只打开一个 page 文件，点击开始。各页相互独立。\r\n"
                   "先尝试 page-01，若卡顿请停止增加规模。积木数包含影子积木，不是官方性能保证。\r\n\r\n";
    int page = 0, peak = 0;
    for (int i = 0; i < int(catalog.size()); ) {
        ++page;
        int end = i + 1, estimate = sizes.at(i) + 165;
        while (end < int(catalog.size()) && end - i < (page == 1 ? firstPageCount : pageLimit)
               && estimate + sizes.at(end) + 4 <= pageTarget) {
            estimate += sizes.at(end) + 4;
            ++end;
        }
        string file = "page-" + string(page < 10 ? "0" : "") + to_string(page) + ".bcm4";
        Suite s(page, i, end);
        auto project = s.build(dir, page == 1 ? dest / "preview.png" : fs::path{});
        int blocks = int(s.p.blocks.size());
        require(blocks <= pageCeiling && (end == i + 1 || blocks <= pageTarget),
                "page too large: " + file + " (" + to_string(blocks) + ")");
        peak = max(peak, blocks);
        auto bytes = project.dump();
        writeFile(dest / file, bytes);
        guide += file + "   " + to_string(blocks) + " 块   " + to_string(bytes.size()) + " 字节\r\n";
        for (int j = i; j < end; ++j)
            guide += "    " + to_string(j + 1) + ". " + catalog[j].label + "   " + catalog[j].source + "\r\n";
        guide += "\r\n";
        cout << file << " | " << i+1 << "-" << end << " | " << blocks << " blocks, " << bytes.size() << " bytes\n";
        i = end;
    }
    writeFile(dest / "INDEX.txt", guide);
    cout << catalog.size() << " cases in " << page << " pages; maximum " << peak << " blocks\n";
}
int wmain(int argc, wchar_t **argv) {
    try {
        if (argc == 4 && wstring(argv[1]) == L"--split") {
            splitSuite(argv[2], argv[3]);
            return 0;
        }
        if (argc != 3 && argc != 4)
            throw runtime_error("make_suite --split examples new_folder | make_suite examples output.bcm4 [background.png]");
        fs::path dir = argv[1], dest = argv[2];
        require(dest.extension() == ".bcm4" && !fs::exists(dest), "provide a new .bcm4 output name");
        if (argc == 4)
            require(fs::path(argv[3]).extension() == ".png" && !fs::exists(argv[3]),
                    "provide a new .png output name");
        Suite s;
        auto project = s.build(dir, argc == 4 ? fs::path(argv[3]) : fs::path());
        auto bytes = project.dump();
        writeFile(dest, bytes);
        cout << s.cases.size() << " projects, " << s.p.blocks.size() << " blocks, " << s.p.vars.size()
             << " variables/lists, " << bytes.size() << " bytes\n";
    } catch (exception &e) {
        cerr << e.what() << "\n";
        return 1;
    }
}
