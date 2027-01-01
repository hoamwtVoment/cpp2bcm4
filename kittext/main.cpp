// KitText: a small, direct textual front end for the same block writer as cpp2bcm4.
// Source is parsed as data. No shell, libclang, C/C++ runtime emulation or eval.
#include "bcm4.hpp"
#include <filesystem>
#include <fstream>
#include <iostream>
#include <map>
#include <cmath>
#define NOMINMAX
#define WIN32_LEAN_AND_MEAN
#include <windows.h>

using namespace bcm;
namespace fs = std::filesystem;

struct Parser {
    string src;
    size_t pos = 0, at = 0;
    string word;
    enum Kind { End, Id, Number, Text, Symbol } kind = End;
    enum Type { Numeric, String, Logic };
    struct Value { Type type; J code; };
    map<string, pair<Type, string>> vars;
    Project p;
    int depth = 0;
    struct Recursion {
        Parser &parser;
        explicit Recursion(Parser &s) : parser(s) {
            if (++parser.depth > 48) parser.error("嵌套层数过多");
        }
        ~Recursion() { --parser.depth; }
    };
    [[noreturn]] void error(string why) const {
        int line = 1, column = 1;
        for (size_t i = 0; i < at; ++i) {
            if (src[i] == '\n') { line++; column = 1; }
            else if ((src[i] & 0xc0) != 0x80) column++;
        }
        throw runtime_error(to_string(line) + ":" + to_string(column) + " " + why);
    }
    static bool initial(unsigned char c) {
        return c == '_' || (c >= 'A' && c <= 'Z') || (c >= 'a' && c <= 'z') || c >= 128;
    }
    static bool digit(char c) { return c >= '0' && c <= '9'; }
    char peek() const { return pos < src.size() ? src[pos] : 0; }
    void next() {
        for (;;) {
            while (isspace((unsigned char)peek())) ++pos;
            if (src.compare(pos, 2, "//") != 0) break;
            while (pos < src.size() && peek() != '\n') ++pos;
        }
        at = pos;
        word.clear();
        if (pos == src.size()) { kind = End; return; }
        char c = src[pos++];
        if (initial(c)) {
            kind = Id;
            while (initial(peek()) || digit(peek())) ++pos;
        } else if (digit(c)) {
            kind = Number;
            while (digit(peek())) ++pos;
            if (peek() == '.') {
                ++pos;
                if (!digit(peek())) error("小数点后需要数字");
                while (digit(peek())) ++pos;
            }
        } else if (c == '"') {
            kind = Text;
            while (pos < src.size() && peek() != '"') {
                if (peek() == '\\') ++pos;
                if (pos < src.size()) ++pos;
            }
            if (pos == src.size()) error("字符串缺少右引号");
            ++pos;
        } else {
            kind = Symbol;
            if ((peek() == '=' && string("=!<>").find(c) != string::npos) ||
                (peek() == c && (c == '&' || c == '|'))) ++pos;
        }
        word = src.substr(at, pos - at);
    }
    bool take(const string &s) {
        if (word != s) return false;
        next();
        return true;
    }
    void need(const string &s) {
        if (!take(s)) error("需要 " + s + "，实际是 " + (kind == End ? "文件末尾" : word));
    }
    string identifier() {
        if (kind != Id) error("需要标识符");
        auto s = word;
        next();
        return s;
    }
    J as(Value e, Type t) {
        if (e.type != t) error(t == Numeric ? "需要数值" : t == Logic ? "需要条件，例如 x > 0" : "需要文本");
        return std::move(e.code);
    }
    vector<Value> arguments() {
        need("(");
        vector<Value> a;
        if (!take(")")) {
            do { a.push_back(expr()); } while (take(","));
            need(")");
        }
        return a;
    }
    Value primary() {
        if (take("(")) {
            auto x = expr();
            need(")");
            return x;
        }
        if (take("-")) {
            auto x = as(expr(7), Numeric);
            if (x.is_number()) return {Numeric, -x.get<double>()};
            return {Numeric, op("MINUS", 0, x)};
        }
        if (take("!")) return {Logic, neg(as(expr(7), Logic))};
        if (kind == Number) {
            double n;
            try { n = stod(word); } catch (...) { error("无效数字"); }
            if (!isfinite(n)) error("数字超出范围");
            next();
            return {Numeric, n};
        }
        if (kind == Text) {
            auto s = J::parse(word, nullptr, false);
            if (!s.is_string() || s.get_ref<const string&>().find('\0') != string::npos)
                error("文本转义无效");
            next();
            return {String, s};
        }
        auto name = identifier();
        if (word == "(") {
            auto a = arguments();
            if (name == "join" && a.size() == 2 && a[0].type != Logic && a[1].type != Logic)
                return {String, join(a[0].code, a[1].code)};
            if (name == "key" && a.size() == 1 && a[0].code.is_string()) {
                auto k = a[0].code.get<string>();
                static const map<string,int> keys{{"Space",32},{"Left",37},{"Up",38},{"Right",39},{"Down",40}};
                int code = keys.contains(k) ? keys.at(k) :
                           k.size() == 1 && k[0] >= 'A' && k[0] <= 'Z' ? int(k[0]) : -1;
                if (code < 0) error("按键需为大写字母、方向键或 Space");
                return {Logic, block("check_key", {{"key_event_type","down"},{"key",to_string(code)}})};
            }
            error("未知函数或参数错误: " + name);
        }
        if (!vars.contains(name)) error("未声明的变量: " + name);
        auto &[t, id] = vars.at(name);
        return {t, getv(id)};
    }
    Value expr(int minPrec = 1) {
        Recursion guard(*this);
        static const map<string,pair<int,string>> ops{
            {"||",{1,"OR"}}, {"&&",{2,"AND"}}, {"==",{3,"EQ"}}, {"!=",{3,"NEQ"}},
            {"<",{4,"LT"}},{">",{4,"GT"}},{"<=",{4,"LTE"}},{">=",{4,"GTE"}},
            {"+",{5,"ADD"}},{"-",{5,"MINUS"}},{"*",{6,"MULTIPLY"}},{"/",{6,"DIVIDE"}},{"%",{6,"MOD"}}};
        auto lhs = primary();
        int chain = 0;
        while (ops.contains(word) && ops.at(word).first >= minPrec) {
            if (++chain > 48) error("表达式过长，请拆成多条赋值");
            auto [prec, opName] = ops.at(word);
            next();
            auto rhs = expr(prec + 1);
            if (prec <= 2)
                lhs = {Logic, op(opName, as(lhs, Logic), as(rhs, Logic), "logic_operation")};
            else if (prec <= 4) {
                if (lhs.type != rhs.type || lhs.type == Logic || (prec == 4 && lhs.type != Numeric))
                    error("比较类型不匹配");
                lhs = {Logic, cmp(opName, lhs.code, rhs.code)};
            } else {
                auto x = as(lhs, Numeric), y = as(rhs, Numeric);
                if ((opName == "MOD" || opName == "DIVIDE") && y == 0) error("除数不能为零");
                lhs = {Numeric, opName == "MOD" ?
                    block("math_modulo", {}, {{"DIVIDEND",x},{"DIVISOR",y}}) : op(opName,x,y)};
            }
        }
        return lhs;
    }
    J command(const string &name, const vector<Value> &args) {
        if (name == "say" && args.size() == 1 && args[0].type != Logic) return say(args[0].code);
        if (name == "goto" && args.size() == 2)
            return block("self_move_to", {}, {{"x",as(args[0], Numeric)},{"y",as(args[1], Numeric)}});
        static const map<string,pair<string,string>> commands{
            {"wait",{"wait","time"}},{"move",{"self_go_forward","steps"}},
            {"turn",{"self_rotate","degrees"}},{"size",{"set_scale","scale"}},
            {"penSize",{"self_set_pen_size","size"}},{"down",{"self_pen_down",""}},
            {"up",{"self_pen_up",""}},{"clear",{"clear_drawing",""}}};
        if (commands.contains(name)) {
            auto [type,slot] = commands.at(name);
            if (slot.empty() && args.empty()) return block(type);
            if (!slot.empty() && args.size() == 1)
                return block(type, {}, {{slot,as(args[0], Numeric)}});
        }
        error("未知指令或参数错误: " + name);
    }
    Code body(bool top = false) {
        Recursion guard(*this);
        need("{");
        Code out;
        while (!take("}")) {
            if (kind == End) error("缺少 }");
            if (take("let")) {
                if (!top) error("请把变量声明放在 start 最外层");
                auto name = identifier();
                if (vars.contains(name) || name == "let" || name == "if" || name == "else" ||
                    name == "repeat" || name == "while" || name == "forever") error("重复或保留的变量名: " + name);
                need("=");
                auto init = expr();
                if (init.type == Logic) error("变量只能储存数字或文本");
                auto k = p.var(name);
                vars.emplace(name, make_pair(init.type, k));
                out.push_back(setv(k, init.code));
                need(";");
            } else if (take("if")) {
                auto test = as(expr(), Logic);
                auto yes = body();
                Code no;
                if (take("else")) no = body();
                out.push_back(choose(test, yes, no));
            } else if (take("repeat")) {
                auto n = as(expr(), Numeric);
                out.push_back(block("repeat_n_times", {}, {{"times",n}}, {{"DO",body()}}));
            } else if (take("while")) {
                auto test = as(expr(), Logic);
                out.push_back(block("repeat_forever_until", {}, {{"condition",neg(test)}}, {{"DO",body()}}));
            } else if (take("forever")) {
                out.push_back(block("repeat_forever", {}, {}, {{"DO",body()}}));
            } else {
                auto name = identifier();
                if (take("=")) {
                    if (!vars.contains(name)) error("未声明的变量: " + name);
                    auto [t,k] = vars.at(name);
                    out.push_back(setv(k, as(expr(), t)));
                } else out.push_back(command(name, arguments()));
                need(";");
            }
        }
        return out;
    }
    J compile(const string &title) {
        if (src.starts_with("\xef\xbb\xbf")) src.erase(0,3);
        if (src.empty() || src.size() > 262144 || src.find('\0') != string::npos ||
            !MultiByteToWideChar(CP_UTF8,MB_ERR_INVALID_CHARS,src.data(),int(src.size()),nullptr,0))
            error("请输入非空 UTF-8 源文件，最大 256 KiB");
        next();
        need("start");
        auto code = body(true);
        if (kind != End) error("只允许一个 start 入口");
        return p.build(title, code, {});
    }
};

int wmain(int argc, wchar_t **argv) {
    SetConsoleOutputCP(CP_UTF8);
    try {
        if (argc < 2 || wstring(argv[1]) == L"--help") {
            cout << "KitText 0.1 | kittext source.kit [-o new.bcm4] [--max-blocks 800] [--check]\n";
            return argc < 2;
        }
        fs::path source = argv[1], dest = source;
        if (source.extension() != ".kit") throw runtime_error("输入文件必须是 .kit");
        dest.replace_extension(".bcm4");
        int limit = 800;
        bool check = false;
        for (int i = 2; i < argc; ++i) {
            wstring option = argv[i];
            if (option == L"-o" && i+1 < argc) dest = argv[++i];
            else if (option == L"--check") check = true;
            else if (option == L"--max-blocks" && i+1 < argc) {
                wstring arg = argv[++i];
                if (arg.empty() || arg.size() > 5 || arg.find_first_not_of(L"0123456789") != wstring::npos)
                    throw runtime_error("积木上限应为 1 至 15000");
                limit = stoi(arg);
                if (limit < 1 || limit > 15000) throw runtime_error("积木上限应为 1 至 15000");
            } else throw runtime_error("参数错误，使用 --help 查看用法");
        }
        if (dest.extension() != ".bcm4") throw runtime_error("输出文件必须是 .bcm4");
        if (fs::file_size(source) > 262144) throw runtime_error("文件超过 256 KiB");
        ifstream f(source, ios::binary);
        if (!f) throw runtime_error("无法读取源码");
        Parser parser;
        parser.src.assign(istreambuf_iterator<char>(f), istreambuf_iterator<char>());
        auto u = source.stem().u8string();
        auto project = parser.compile(string(u.begin(), u.end()));
        auto blocks = parser.p.blocks.size();
        if (blocks > size_t(limit))
            throw runtime_error("生成 " + to_string(blocks) + " 块，超过当前预算 " + to_string(limit) + "，未写入文件");
        auto data = project.dump();
        if (!check) {
            auto tmp = dest;
            tmp += "." + id() + ".tmp";
            try {
                ofstream stream(tmp, ios::binary);
                stream.exceptions(ios::badbit | ios::failbit);
                stream << data;
                stream.close();
                if (!MoveFileExW(tmp.c_str(),dest.c_str(),0))
                    throw runtime_error("无法保存，目标可能已存在。请使用新文件名。");
            } catch (...) {
                error_code ec;
                fs::remove(tmp, ec);
                throw;
            }
        }
        cout << (check ? "CHECK OK" : "SAVED") << " | " << blocks << " blocks, "
             << parser.p.vars.size() << " variables, " << data.size() << " bytes\n";
    } catch (const exception &e) {
        cerr << "KitText: " << e.what() << "\n";
        return 1;
    }
}
