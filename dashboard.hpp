#pragma once
// Static artwork only. GDI+ draws into an in-memory bitmap; no window or screen is opened.
#define NOMINMAX
#include <windows.h>
#include <gdiplus.h>
#include <objidl.h>
#include <filesystem>
#include <fstream>
#include <vector>
#include <string>
#include <stdexcept>
#include <memory>
#include "catalog.hpp"

namespace board {
using namespace Gdiplus;
using std::string;
using std::wstring;
inline wstring wide(const string &s) {
    int n = MultiByteToWideChar(CP_UTF8, MB_ERR_INVALID_CHARS, s.data(), int(s.size()), nullptr, 0);
    wstring w(n, L' ');
    if (n)
        MultiByteToWideChar(CP_UTF8, 0, s.data(), int(s.size()), w.data(), n);
    return w;
}
inline constexpr int columnWidth = 456, statusCenter = 402;
inline int rows(int count) { return (count + 1) / 2; }
inline int x(int i, int count) { return 32 + (i / rows(count)) * columnWidth; }
inline int dy(int count) { return 528 / rows(count); }
inline int y(int i, int count) { return 122 + dy(count) / 2 + (i % rows(count)) * dy(count); }
inline string encode(const std::vector<unsigned char> &data) {
    static constexpr char abc[] = "ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz0123456789+/";
    string s = "data:image/png;base64,";
    for (size_t i = 0; i < data.size(); i += 3) {
        unsigned b = data[i] << 16;
        if (i + 1 < data.size())
            b |= data[i + 1] << 8;
        if (i + 2 < data.size())
            b |= data[i + 2];
        s += abc[b >> 18];
        s += abc[(b >> 12) & 63];
        s += i + 1 < data.size() ? abc[(b >> 6) & 63] : '=';
        s += i + 2 < data.size() ? abc[b & 63] : '=';
    }
    return s;
}
struct Engine {
    ULONG_PTR token{};
    Engine() {
        GdiplusStartupInput input;
        if (GdiplusStartup(&token, &input, nullptr) != Ok)
            throw std::runtime_error("GDI+ init");
    }
    ~Engine() { GdiplusShutdown(token); }
};
inline string make(const std::vector<Row> &tests, const std::filesystem::path &preview = {},
                   int page = 0, int offset = 0) {
    Engine engine;
    Bitmap png(960, 720, PixelFormat32bppARGB);
    const unsigned navy = 0xff112d46, ink = 0xff122e45, secondary = 0xff466279, muted = 0xff62788c,
                   white = 0xffffffff, pale = 0xffeef4f7, accent = 0xff35e3ba;
    int count = int(tests.size());
    {
        Graphics g(&png);
        g.SetSmoothingMode(SmoothingModeAntiAlias);
        g.SetTextRenderingHint(TextRenderingHintAntiAliasGridFit);
        g.Clear(Color(pale));
        auto box = [&](int left, int top, int w, int h, unsigned c) {
            SolidBrush brush{Color(c)};
            g.FillRectangle(&brush, left, top, w, h);
        };
        auto circle = [&](int left, int top, int d, unsigned c) {
            SolidBrush brush{Color(c)};
            g.FillEllipse(&brush, left, top, d, d);
        };
        auto text = [&](string title, int left, int cy, int width, int size, unsigned c,
                        bool bold = false, bool mono = false) {
            Font font(mono ? L"Consolas" : L"Microsoft YaHei UI", REAL(size),
                      bold ? FontStyleBold : FontStyleRegular, UnitPixel);
            if (font.GetLastStatus() != Ok)
                throw std::runtime_error("Missing font for board");
            SolidBrush brush{Color(c)};
            StringFormat fmt;
            fmt.SetLineAlignment(StringAlignmentCenter);
            fmt.SetFormatFlags(StringFormatFlagsNoWrap);
            RectF rect(REAL(left), REAL(cy - 24), REAL(width), 48.f);
            if (g.DrawString(wide(title).c_str(), -1, &font, rect, &fmt, &brush) != Ok)
                throw std::runtime_error("board text");
        };
        box(0, 0, 960, 105, navy);
        box(32, 25, 6, 54, accent);
        text(page ? "轻量自测" : "编译器自测", 52, 51, 255, 38, white, true);
        text(page ? "PAGE  " + std::to_string(page) + "    /    C++" : "C / C++  →  BCM4",
             289, 42, 305, 23, accent, true, true);
        text(std::to_string(count) + (page ? " 个项目    ·    点击「开始」运行本页" : " 个项目    ·    点击「开始」运行全部"), 288, 72, 358, 16,
             0xffc0d7e3);
        box(685, 24, 243, 57, white);
        if (page) {
            text("编号", 48, 133, 80, 16, muted, true);
            text("测试 / 源文件", 120, 133, 260, 16, muted, true);
            text("预期输出", 400, 133, 300, 16, muted, true);
            text("实测", pageStatusX - 18, 133, 82, 16, muted, true);
            for (int i = 0; i < count; ++i) {
                int cy = pageY(i), no = offset + i + 1;
                const auto &row = tests.at(i);
                box(32, cy - 36, 896, 72, white);
                box(32, cy - 36, 4, 72, 0xff1ea693);
                text((no < 10 ? "0" : "") + std::to_string(no), 48, cy, 64, 24, muted, true, true);
                text(row.label, 120, cy - 12, 272, 21, ink, true);
                text(row.source, 120, cy + 14, 265, 17, secondary, false, true);
                auto sample = row.expected;
                while (!sample.empty() && sample.back() == '\n')
                    sample.pop_back();
                text(sample, 400, cy, 392, sample.size() > 30 ? 15 : 19, ink, false, true);
                box(pageStatusX - 46, cy - 23, 92, 46, 0xffe7f0f4);
            }
            text("此页独立运行，无需先打开其他工程。", 32, 640, 650, 17, secondary);
        }
        for (int col = 0; !page && col < 2; col++) {
            int left = 32 + columnWidth * col;
            box(left, 122, 440, dy(count) * rows(count), white);
            box(left, 118, 440, 4, 0xffb9cfd9);
        }
        for (int i = 0; !page && i < count; i++) {
            auto &row = tests.at(i);
            int l = x(i, count), cy = y(i, count);
            int h = dy(count);
            if ((i % rows(count)) % 2)
                box(l, cy - h / 2, 440, h, 0xfff8fbfc);
            text((i < 9 ? "0" : "") + std::to_string(i + 1), l + 13, cy, 44,
                 h < 24 ? 16 : 18, muted, true, true);
            text(row.label, l + 59, cy, 178, h < 24 ? 15 : h < 26 ? 16 : 18, ink, true);
            text(row.source, l + 223, cy, 150, h < 24 ? 14 : 15, secondary, false, true);
            int halfHeight = (h - 2) / 2;
            box(l + statusCenter - 25, cy - halfHeight, 50, 2 * halfHeight, 0xffe7f0f4);
            box(l + 15, cy + (h - 1) / 2, 410, 1, 0xffe6eef1);
        }
        box(0, 666, 960, 54, white);
        circle(35, 687, 12, 0xff07866b);
        text("通过", 54, 693, 70, 17, ink, true);
        circle(138, 687, 12, 0xffce354e);
        text("失败", 157, 693, 70, 17, ink, true);
        circle(239, 687, 12, 0xffb8cbd4);
        text("待测", 258, 693, 70, 17, secondary);
        text("失败时查看「测试记录」列表中的实测值", 335, 693, 456, 17, secondary);
        text(page ? "KIT / LITE" : "KIT / 07", 784, 693, 132, 19, muted, true, true);
    }
    CLSID codec = {0x557cf406, 0x1a04, 0x11d3, {0x9a, 0x73, 0x00, 0x00, 0xf8, 0x1e, 0xf3, 0x2e}};
    IStream *raw = nullptr;
    if (FAILED(CreateStreamOnHGlobal(nullptr, TRUE, &raw)))
        throw std::runtime_error("bitmap buffer");
    std::unique_ptr<IStream, void (*)(IStream *)> stream(raw, [](IStream *s) { s->Release(); });
    if (png.Save(raw, &codec, nullptr) != Ok)
        throw std::runtime_error("PNG encoder");
    STATSTG stat{};
    raw->Stat(&stat, STATFLAG_NONAME);
    raw->Seek({}, STREAM_SEEK_SET, nullptr);
    std::vector<unsigned char> bytes(stat.cbSize.LowPart);
    ULONG got = 0;
    if (FAILED(raw->Read(bytes.data(), ULONG(bytes.size()), &got)) || got != bytes.size())
        throw std::runtime_error("read PNG");
    if (!preview.empty())
        std::ofstream(preview, std::ios::binary).write((const char *)bytes.data(), bytes.size());
    return encode(bytes);
}
} // namespace board
