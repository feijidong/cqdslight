#include "app.h"
#include <set>
namespace {
HWND win, edit;
HFONT editFont;
HBRUSH editBG;
float dpi = 1, displayScale = 1;
bool previewPending = false;
int W = 1190, H = 750, indexNow = 0, mode = 1, drag = 0, hover = -1, progress = 0, total = 0;
Settings opt, choice;
Adjustment favorite;
Paths files{fs::path{}};
Frame frame;
Output before, after;
Histogram histogram{};
std::thread worker;
std::atomic<bool> stop = false;
bool loading = false, running = false, modal = false, all = false, sheet = false, closing = false;
wstring status;
fs::path last;
float split = .5f;
int photoX = 0, photoW = 0;
enum Act {
    Open,
    ExportAll,
    ExportOne,
    Guide,
    Compare,
    ChangeMode,
    Prev,
    Next,
    SetPreset,
    MoveEV,
    MoveShadow,
    Reset,
    Save,
    Use,
    Format,
    Chart,
    Where,
    Browse,
    Cancel,
    Go,
    Reveal,
    Stop
};
struct Hit {
    Act act;
    int value;
    RECT r;
};
std::vector<Hit> hits;
constexpr UINT Loaded = WM_APP + 1, Finished = WM_APP + 2, Step = WM_APP + 3;
struct Preview {
    Frame f;
    wstring error;
};
struct Batch {
    Paths out;
    wstring errors;
    int failed = 0;
};
bool busy() {
    return loading || running;
}
int side() {
    return W - 308;
}
int px(int x) {
    return int(x * dpi + .5f);
}
void paint() {
    InvalidateRect(win, nullptr, FALSE);
}
int hit(int x, int y) {
    for (int i = (int)hits.size() - 1; i >= 0; --i)
        if (PtInRect(&hits[i].r, POINT{x, y}))
            return i;
    return -1;
}
void spot(Act a, int x, int y, int w, int h, int value = 0) {
    if (!busy() || a == Stop)
        hits.push_back({a, value, {x, y, x + w, y + h}});
}
void btn(Canvas &c, Act a, wstring label, int x, int y, int w, int h, bool active = false, int value = 0) {
    int id = hits.size();
    spot(a, x, y, w, h, value);
    bool over = hover == id;
    c.box(x, y, w, h, active ? (over ? 0x89f8de : accent) : (over ? 0x414b50 : field), 8);
    c.label(label, x, y, w, h, 14, active ? ink : text, true, 1);
}
void link(Canvas &c, Act a, wstring t, int x, int y, int w, int h, int align = 1) {
    c.label(t, x, y, w, h, 13, hover == int(hits.size()) ? text : accent, false, align);
    spot(a, x, y, w, h);
}
void layout() {
    if (!edit)
        return;
    int x = (W - 494) / 2, y = (H - 426) / 2;
    MoveWindow(edit, px(x + 81), px(y + 192), px(374), px(24), TRUE);
    ShowWindow(edit, modal && choice.location == 1 ? SW_SHOWNA : SW_HIDE);
}
void font() {
    auto newFont = CreateFontW(-px(15), 0, 0, 0, FW_MEDIUM, FALSE, FALSE, FALSE, DEFAULT_CHARSET, 0, 0,
                               CLEARTYPE_QUALITY, 0, L"Microsoft YaHei UI");
    SendMessageW(edit, WM_SETFONT, (WPARAM)newFont, TRUE);
    if (editFont)
        DeleteObject(editFont);
    editFont = newFont;
}
void redrawImage(bool base = false) {
    if (frame.w) {
        if (base)
            before = process(frame, presets[0], opt.png);
        after = process(frame, opt.adj, opt.png, &histogram);
    }
    paint();
}
void selectFile(int i) {
    if (busy() || i < 0 || i >= int(files.size()))
        return;
    indexNow = i;
    last.clear();
    status = L"正在读取照片…";
    loading = true;
    split = .5f;
    frame = {};
    before = {};
    after = {};
    histogram = {};
    paint();
    worker = std::thread([path = files[i]] {
        auto out = new Preview;
        try {
            out->f = load(path, 1600);
        } catch (const wchar_t *e) {
            out->error = e;
        } catch (...) {
            out->error = L"读取失败，请检查文件或可用内存";
        }
        PostMessageW(win, Loaded, 0, (LPARAM)out);
    });
}
void openFiles(Paths paths) {
    if (paths.empty() || busy() || modal)
        return;
    Paths good;
    for (auto &file : paths) {
        auto e = file.extension().wstring();
        for (auto &c : e)
            c = towlower(c);
        static const std::set<wstring> formats = {L".jpg",  L".jpeg", L".png",  L".heic",
                                                  L".heif", L".tif",  L".tiff", L".webp"};
        if (formats.count(e))
            good.push_back(file);
    }
    if (good.empty()) {
        MessageBoxW(win, L"支持 JPEG、PNG、HEIC、HEIF、TIFF 和 WebP 照片。", L"cqdslight", MB_OK);
        return;
    }
    files = std::move(good);
    selectFile(0);
}
void save() {
    if (!validFolder(choice)) {
        MessageBoxW(win, L"请填写有效的单个文件夹名，或选择导出位置。", L"cqdslight", MB_OK);
        return;
    }
    opt = choice;
    preferences(opt, true);
    modal = false;
    layout();
    SetFocus(win);
    Paths jobs = all ? files : Paths{files[indexNow]};
    stop = false;
    running = true;
    progress = 1;
    total = jobs.size();
    last.clear();
    status.clear();
    paint();
    worker = std::thread([jobs = std::move(jobs), o = opt, chartMode = sheet] {
        auto batch = new Batch;
        for (size_t i = 0; i < jobs.size() && !stop; ++i) {
            PostMessageW(win, Step, i + 1, 0);
            wstring error;
            try {
                batch->out.push_back(outputFile(o, jobs[i], chartMode));
            } catch (const wchar_t *e) {
                error = e;
            } catch (...) {
                error = L"无法导出，请检查文件、权限和磁盘空间";
            }
            if (!error.empty() && ++batch->failed <= 5)
                batch->errors += jobs[i].filename().wstring() + L"  " + error + L"\n";
        }
        PostMessageW(win, Finished, 0, (LPARAM)batch);
    });
}
void dialog(Canvas &c) {
    hits.clear();
    gd::SolidBrush shade(gd::Color(162, 0, 0, 0));
    c.g.FillRectangle(&shade, 0, 0, W, H);
    int x = (W - 494) / 2, y = (H - 426) / 2;
    c.box(x, y, 494, 426, panel, 16);
    c.box(x, y, 494, 426, edge, 16, true);
    x += 24;
    c.label(sheet ? L"保存手机对照图" : L"选择导出位置", x, y + 13, 445, 35, 20, text, true);
    auto hint = files[indexNow].empty() ? L"内置示例以系统「图片」文件夹为源位置。"
                : sheet                 ? L"将四档亮度合并成一张 JPEG，方便在手机相册中比较。"
                : all                   ? L"批量导出时，前两项按各自的源文件夹分别保存。"
                                        : L"保留原图尺寸，生成 sRGB、SDR 副本。";
    c.label(hint, x, y + 48, 450, 25, 13, muted);
    for (int i = 0; i < 3; i++) {
        int top = y + (i == 0 ? 84 : i == 1 ? 141 : 239);
        bool on = choice.location == i;
        c.box(x, top, 446, i == 1 ? 89 : 48, on ? 0x203d3b : field, 9);
        if (on)
            c.box(x, top, 446, i == 1 ? 89 : 48, accent, 9, true);
        c.box(x + 15, top + 16, 15, 15, on ? accent : muted, 7, !on);
        c.label(i == 0   ? L"源文件夹"
                : i == 1 ? L"在源文件夹下新建文件夹"
                         : L"自定义位置",
                x + 43, top, 300, 47, 15, on ? accent : text, true);
        spot(Where, x, top, 446, i == 1 ? 89 : 48, i);
        if (i == 1) {
            c.box(x + 44, top + 45, 384, 36, bg, 6);
            if (!on)
                c.label(choice.name, x + 57, top + 45, 360, 36, 14, muted);
        }
        if (i == 2)
            btn(c, Browse, L"选择文件夹…", x + 316, top + 7, 120, 34);
    }
    wstring path = choice.location == 2 && choice.other.empty() ? L"请选择文件夹"
                                                                : folder(choice, files[indexNow]).wstring();
    if (path.size() > 47)
        path = path.substr(0, 9) + L"…" + path.substr(path.size() - 36);
    c.label(L"保存到   " + path, x, y + 298, 450, 25, 13);
    c.label(L"同名文件夹会复用，照片自动编号，不覆盖原图。", x, y + 325, 450, 25, 13, muted);
    btn(c, Cancel, L"取消", x + 204, y + 365, 90, 38);
    btn(c, Go, sheet ? L"生成对照图" : L"导出 " + to_wstring(all ? files.size() : 1) + L" 张照片", x + 306,
        y + 365, 140, 38, true);
}
void draw(Canvas &c) {
    hits.clear();
    int sx = side(), x = sx + 22, w = 264, mid = sx / 2;
    c.g.Clear(rgb(0x111315));
    c.box(0, 0, W, 62, panel);
    c.box(sx, 62, 308, H - 62, panel);
    c.box(0, 61, W, 1, edge);
    c.box(sx, 62, 1, H - 62, edge);
    c.box(0, H - 62, sx, 62, panel);
    c.box(0, H - 62, sx, 1, edge);
    gd::SolidBrush mint(rgb(accent));
    gd::Pen pen(rgb(accent), 2.3f);
    c.g.FillPie(&mint, 26, 25, 22, 22, 180.f, 180.f);
    for (int j = 0; j < 5; ++j) {
        double a = (200 + j * 35) * 3.14159 / 180;
        c.g.DrawLine(&pen, 37.f + float(cos(a)) * 14, 36.f + float(sin(a)) * 14, 37.f + float(cos(a)) * 18,
                     36.f + float(sin(a)) * 18);
    }
    c.box(19, 39, 36, 2, accent);
    c.box(26, 44, 22, 2, accent);
    c.label(L"cqdslight", 66, 0, 125, 61, 21, text, true);
    c.box(193, 21, 1, 20, edge);
    bool multi = files.size() > 1;
    c.label(files[indexNow].empty() ? L"山间湖畔.jpg    ·    示例" : files[indexNow].filename().wstring(),
            206, 0, W - (multi ? 660 : 550), 61, 14, muted);
    link(c, Guide, L"使用帮助", W - (multi ? 437 : 327), 10, 80, 42);
    btn(c, Open, L"＋  导入照片", W - (multi ? 350 : 240), 13, 105, 36);
    if (multi)
        btn(c, ExportOne, L"导出当前", W - 235, 13, 97, 36);
    btn(c, ExportAll, multi ? L"导出全部" : L"导出照片", W - 127, 13, 106, 36, true);
    int areaH = H - 124;
    if (frame.w) {
        auto ratio = std::min((sx - 48.) / frame.w, (areaH - 42.) / frame.h);
        int pw = std::max(1, int(frame.w * ratio)), ph = std::max(1, int(frame.h * ratio)), l = (sx - pw) / 2,
            t = (H - ph) / 2, k = l + int(split * pw);
        photoX = l;
        photoW = pw;
        auto cut = [&](Output &im, int a, int b) {
            auto state = c.g.Save();
            c.g.SetClip(gd::Rect(a, t, b - a, ph));
            photo(c.g, im, l, t, pw, ph);
            c.g.Restore(state);
        };
        if (mode == 1) {
            cut(before, l, k);
            cut(after, k, l + pw);
            spot(Compare, l, t, pw, ph);
            if (k - l > 90) {
                c.box(l + 12, t + 12, 60, 28, bg, 7);
                c.label(L"原图", l + 12, t + 12, 60, 28, 13, text, true, 1);
            }
            if (l + pw - k > 90) {
                c.box(l + pw - 86, t + 12, 74, 28, bg, 7);
                c.label(L"处理后", l + pw - 86, t + 12, 74, 28, 13, text, true, 1);
            }
            c.box(k, t, 2, ph, 0xffffff);
            c.box(k - 17, H / 2 - 17, 35, 35, 0xffffff, 17);
            gd::Pen arrow(rgb(bg), 2);
            for (int d : {-1, 1})
                for (int j : {-1, 1})
                    c.g.DrawLine(&arrow, k + d * 4, H / 2 + j * 5, k + d * 9, H / 2);
        } else
            photo(c.g, mode == 0 ? before : after, l, t, pw, ph);
        c.label(to_wstring(frame.origW) + L" × " + to_wstring(frame.origH), 21, H - 61, 145, 60, 13, muted);
    }
    for (int i = 0; i < 3; i++) {
        int l = mid - 112 + i * 75;
        c.box(l, H - 48, 71, 34, i == mode ? 0x414b50 : bg, 7);
        c.label(i == 0   ? L"原图"
                : i == 1 ? L"对比"
                         : L"效果",
                l, H - 48, 71, 34, 14, i == mode ? text : muted, true, 1);
        spot(ChangeMode, l, H - 48, 71, 34, i);
    }
    if (multi) {
        if (indexNow)
            btn(c, Prev, L"‹", sx - 168, H - 48, 33, 34);
        c.label(to_wstring(indexNow + 1) + L" / " + to_wstring(files.size()), sx - 136, H - 48, 84, 34, 13,
                text, true, 1);
        if (indexNow + 1 < int(files.size()))
            btn(c, Next, L"›", sx - 54, H - 48, 33, 34);
    } else
        c.label(L"可拖入多张照片", sx - 151, H - 61, 130, 60, 13, muted, false, 2);
    if (!status.empty() || running) {
        int cy = frame.w ? H - 124 : H / 2 - 23, span = std::min(520, sx - 40);
        c.box(mid - span / 2, cy, span, 46, bg, 10);
        wstring label = running ? (stop ? L"正在完成当前照片…"
                                        : L"正在导出   " + to_wstring(progress) + L" / " + to_wstring(total))
                                : status;
        bool action = !last.empty() || (running && total > 1);
        c.label(label, mid - span / 2 + 10, cy, span - (action ? 135 : 20), 46, 14, text, false, 1);
        if (action)
            link(c, running ? Stop : Reveal, running ? L"停止后续" : L"打开所在位置", mid + span / 2 - 123,
                 cy, 114, 46);
    }
    int pad = std::clamp((H - 620) / 7, 0, 18);
    c.label(L"输出直方图", x, 73, w, 26, 14, text, true);
    c.label(L"RGB", x, 73, w, 26, 12, muted, false, 2);
    int height = 58 + pad * 2, y = 108 + height;
    c.box(x, 108, w, height, bg, 7);
    for (int j = 1; j <= 3; j++)
        c.box(x + j * w / 4, 110, 1, height - 4, edge);
    int peak = 1;
    for (auto &row : histogram)
        for (int n : row)
            peak = std::max(n, peak);
    for (int k = 0; k < 3; k++) {
        gd::PointF pts[130];
        pts[0] = {(float)x, float(y)};
        pts[129] = {float(x + w), float(y)};
        for (int i = 0; i < 128; ++i)
            pts[i + 1] = {x + i * w / 127.f, y - (height - 3) * sqrtf(histogram[k][i] / float(peak))};
        unsigned colors[] = {0xff6269, 0x4deaac, 0x629cff};
        gd::SolidBrush fill(gd::Color(0x70000000 | colors[k]));
        gd::Pen outline(rgb(colors[k]), .9f);
        c.g.FillPolygon(&fill, pts, 130);
        c.g.DrawLines(&outline, pts + 1, 128);
    }
    c.label(L"源文件", x, y + 5, 64, 28, 12, muted);
    c.label(frame.w ? frame.label : L"—", x + 62, y + 5, w - 62, 28, 12, text, false, 2);
    y += 41 + pad / 2;
    c.box(x, y, w, 1, edge);
    c.label(L"亮度补偿", x, y + 9, w, 26, 16, text, true);
    link(c, Reset, L"重置", x + w - 65, y + 7, 65, 30, 2);
    y += 43 + pad / 3;
    for (int i = 0; i < 4; i++) {
        auto left = x + i * 68;
        bool on = opt.adj == presets[i];
        c.box(left, y, 60, 51, on ? 0x24413c : field, 8);
        if (on)
            c.box(left, y, 60, 51, accent, 8, true);
        c.label(wstring(1, L'A' + i), left, y + 3, 60, 23, 14, on ? accent : text, true, 1);
        c.label(titles[i], left, y + 23, 60, 24, 12, on ? accent : muted, false, 1);
        spot(SetPreset, left, y, 60, 51, i);
    }
    y += 60 + pad / 2;
    for (int i = 0; i < 2; i++) {
        int pos = x + int((i ? opt.adj.shadows / 40. : (opt.adj.ev + 50) / 200.) * w);
        c.label(i ? L"暗部提亮" : L"曝光补偿", x, y, 124, 26, 14);
        c.label(i ? L"+" + to_wstring(opt.adj.shadows) : evText(opt.adj.ev), x + 130, y, 134, 26, 14, accent,
                true, 2);
        c.box(x, y + 35, w, 4, edge);
        c.box(x, y + 35, pos - x, 4, accent);
        c.box(pos - 6, y + 29, 12, 16, text, 6);
        spot(i ? MoveShadow : MoveEV, x - 8, y + 24, w + 16, 26);
        y += 51 + pad / 2;
    }
    link(c, Use, L"套用默认", x, y, 90, 28, 0);
    link(c, Save, L"设为我的默认值", x + 104, y, 160, 28, 2);
    y += 36 + pad / 2;
    c.box(x, y, w, 1, edge);
    c.label(L"导出设置", x, y + 11, 120, 34, 16, text, true);
    btn(c, Format, L"JPEG", x + 126, y + 13, 68, 30, !opt.png, 0);
    btn(c, Format, L"PNG", x + 198, y + 13, 66, 30, opt.png, 1);
    c.label(opt.png ? L"sRGB  ·  SDR  ·  原尺寸  ·  保留透明" : L"sRGB  ·  SDR  ·  原尺寸  ·  质量 96%", x,
            y + 47, w, 26, 13, muted);
    y = H - 83;
    c.box(x, y, w, 66, 0x213735, 10);
    c.box(x, y, w, 66, 0x355c55, 10, true);
    c.box(x + 16, y + 15, 22, 36, accent, 5, true);
    c.box(x + 23, y + 45, 8, 2, accent);
    c.label(L"生成手机对照图", x + 53, y + 8, 207, 26, 15, text, true);
    c.label(L"在手机上比较 A–D 四档亮度", x + 53, y + 32, 207, 24, 12, muted);
    spot(Chart, x, y, w, 66);
    if (modal)
        dialog(c);
}
void move(int x) {
    if (drag == 1)
        split = std::clamp(float(x - photoX) / photoW, .026f, .974f);
    else {
        double r = std::clamp((x - side() - 22) / 264., 0., 1.);
        if (drag == 2)
            opt.adj.ev = 5 * int(r * 40 + .5) - 50;
        else
            opt.adj.shadows = int(r * 40 + .5);
        if (!previewPending) {
            previewPending = true;
            SetTimer(win, 1, 24, nullptr);
        }
    }
    paint();
}
void act(Act a, int val = 0, int x = 0) {
    if (busy() && a != Stop)
        return;
    if (modal && a != Where && a != Cancel && a != Browse && a != Go)
        return;
    switch (a) {
    case Open:
        openFiles(pick(win, false, true, L"导入照片"));
        break;
    case Guide:
        MessageBoxW(
            win,
            L"1. 导入修好的成片，点击「生成手机对照图」。\n2. "
            L"把原文件传到手机，在相册里打开。尽量让两块屏幕上的白色看起来一样亮。\n3. "
            L"选最接近电脑原图的一档，微调后可设为默认值。\n4. "
            L"按原尺寸导出副本，批量导出会使用同一设置。\n\nA 档只做色彩转换。原图预览为 SDR 版本，HDR "
            L"高光可能变化。JPEG 透明区填白，PNG 保留透明。不复制位置和拍摄信息。\n\nCtrl+O 导入    Ctrl+E "
            L"导出    Ctrl+K 对照图\n左右方向键切换照片，Ctrl+B 切换预览。",
            L"cqdslight  ·  手机亮度校准", MB_OK);
        break;
    case ExportOne:
    case ExportAll:
    case Chart:
        all = a == ExportAll && files.size() > 1;
        sheet = a == Chart;
        if (!frame.w && !all)
            break;
        choice = opt;
        modal = true;
        SetWindowTextW(edit, choice.name.c_str());
        layout();
        break;
    case Compare:
    case MoveEV:
    case MoveShadow:
        drag = a == Compare ? 1 : a == MoveEV ? 2 : 3;
        SetCapture(win);
        move(x);
        break;
    case ChangeMode:
        mode = val;
        break;
    case Prev:
        selectFile(indexNow - 1);
        break;
    case Next:
        selectFile(indexNow + 1);
        break;
    case Reset:
    case SetPreset:
    case Use:
        opt.adj = a == Use ? favorite : a == Reset ? presets[2] : presets[val];
        redrawImage();
        break;
    case Format:
        opt.png = val;
        redrawImage(true);
        break;
    case Save:
        preferences(opt, true, true);
        favorite = opt.adj;
        last.clear();
        status = L"已保存亮度设置，今后启动时自动使用";
        SetTimer(win, 2, 3000, nullptr);
        break;
    case Where:
        choice.location = val;
        layout();
        if (val == 1) {
            SetFocus(edit);
            SendMessageW(edit, EM_SETSEL, 0, -1);
        } else
            SetFocus(win);
        break;
    case Browse: {
        auto dir = pick(win, true, false, L"选择导出文件夹");
        if (!dir.empty()) {
            choice.location = 2;
            choice.other = dir[0];
            layout();
        }
    } break;
    case Cancel:
        modal = false;
        layout();
        SetFocus(win);
        break;
    case Go:
        save();
        break;
    case Reveal: {
        auto pid = ILCreateFromPathW(last.c_str());
        if (pid) {
            SHOpenFolderAndSelectItems(pid, 0, nullptr, 0);
            ILFree(pid);
        }
    } break;
    case Stop:
        stop = true;
        break;
    }
    hover = -1;
    paint();
}
LRESULT CALLBACK proc(HWND h, UINT m, WPARAM wp, LPARAM lp) {
    switch (m) {
    case WM_CREATE: {
        win = h;
        displayScale = GetDpiForWindow(h) / 96.f;
        editBG = CreateSolidBrush(RGB(20, 23, 27));
        edit = CreateWindowExW(0, L"EDIT", L"", WS_CHILD | ES_AUTOHSCROLL | WS_TABSTOP, 0, 0, 0, 0, h,
                               (HMENU)8, GetModuleHandleW(nullptr), nullptr);
        SendMessageW(edit, EM_SETLIMITTEXT, 180, 0);
        font();
        DragAcceptFiles(h, TRUE);
        BOOL dark = TRUE;
        DwmSetWindowAttribute(h, 20, &dark, sizeof(dark));
        return 0;
    }
    case WM_CTLCOLOREDIT:
        SetTextColor((HDC)wp, RGB(239, 243, 244));
        SetBkColor((HDC)wp, RGB(20, 23, 27));
        return (LRESULT)editBG;
    case WM_COMMAND:
        if ((HWND)lp == edit && HIWORD(wp) == EN_CHANGE && modal) {
            wchar_t txt[256];
            GetWindowTextW(edit, txt, 256);
            choice.name = txt;
            paint();
        }
        return 0;
    case WM_DPICHANGED: {
        displayScale = HIWORD(wp) / 96.f;
        auto r = (RECT *)lp;
        font();
        SetWindowPos(h, nullptr, r->left, r->top, r->right - r->left, r->bottom - r->top, SWP_NOZORDER);
        return 0;
    }
    case WM_GETMINMAXINFO: {
        auto mm = (MINMAXINFO *)lp;
        mm->ptMinTrackSize = {900, 640};
        return 0;
    }
    case WM_SIZE:
        if (wp != SIZE_MINIMIZED && LOWORD(lp) && HIWORD(lp)) {
            float next = std::min({displayScale, LOWORD(lp) / 920.f, HIWORD(lp) / 620.f});
            if (dpi != next) {
                dpi = next;
                font();
            }
            W = int(LOWORD(lp) / dpi);
            H = int(HIWORD(lp) / dpi);
            layout();
            paint();
        }
        return 0;
    case WM_ERASEBKGND:
        return 1;
    case WM_PAINT: {
        PAINTSTRUCT ps{};
        HDC dc = BeginPaint(h, &ps);
        if (W > 0 && H > 0) {
            gd::Bitmap b(px(W) + 2, px(H) + 2, PixelFormat32bppPARGB);
            {
                Canvas c(&b, dpi);
                draw(c);
            }
            gd::Graphics g(dc);
            g.DrawImage(&b, 0, 0, px(W) + 2, px(H) + 2);
        }
        EndPaint(h, &ps);
        return 0;
    }
    case WM_MOUSEMOVE: {
        int x = int(GET_X_LPARAM(lp) / dpi), y = int(GET_Y_LPARAM(lp) / dpi);
        if (drag) {
            move(x);
            SetCursor(LoadCursorW(nullptr, IDC_SIZEWE));
        } else {
            int id = hit(x, y);
            if (id != hover) {
                hover = id;
                paint();
            }
            bool slider =
                id >= 0 && (hits[id].act == Compare || hits[id].act == MoveEV || hits[id].act == MoveShadow);
            SetCursor(LoadCursorW(nullptr, slider ? IDC_SIZEWE : id >= 0 ? IDC_HAND : IDC_ARROW));
        }
        return 0;
    }
    case WM_LBUTTONDOWN: {
        int x = int(GET_X_LPARAM(lp) / dpi), i = hit(x, int(GET_Y_LPARAM(lp) / dpi));
        if (i >= 0)
            act(hits[i].act, hits[i].value, x);
        return 0;
    }
    case WM_LBUTTONUP:
    case WM_CAPTURECHANGED:
        if (drag) {
            int old = drag;
            drag = 0;
            if (GetCapture() == h)
                ReleaseCapture();
            if (old > 1) {
                KillTimer(h, 1);
                previewPending = false;
                redrawImage();
            }
        }
        return 0;
    case WM_TIMER:
        KillTimer(h, wp);
        if (wp == 1) {
            previewPending = false;
            redrawImage();
        } else if (!busy() && frame.w) {
            status.clear();
            paint();
        }
        return 0;
    case WM_DROPFILES: {
        HDROP drop = (HDROP)wp;
        UINT count = DragQueryFileW(drop, 0xffffffff, nullptr, 0);
        Paths p;
        for (UINT i = 0; i < count; i++) {
            UINT n = DragQueryFileW(drop, i, nullptr, 0) + 1;
            wstring buf(n, 0);
            if (DragQueryFileW(drop, i, buf.data(), n))
                p.emplace_back(buf.c_str());
        }
        DragFinish(drop);
        openFiles(std::move(p));
        return 0;
    }
    case Loaded: {
        worker.join();
        loading = false;
        std::unique_ptr<Preview> result((Preview *)lp);
        if (closing) {
            DestroyWindow(h);
            return 0;
        }
        frame = std::move(result->f);
        status = result->error;
        redrawImage(true);
        return 0;
    }
    case Step:
        progress = int(wp);
        paint();
        return 0;
    case Finished: {
        worker.join();
        running = false;
        std::unique_ptr<Batch> result((Batch *)lp);
        if (!result->out.empty())
            last = result->out[0];
        status = (sheet && result->out.size() ? L"对照图已保存，请传到手机查看"
                                              : L"已导出 " + to_wstring(result->out.size()) + L" 张照片") +
                 (stop ? wstring(L"，其余已停止") : L"");
        if (result->failed)
            MessageBoxW(h, (to_wstring(result->failed) + L" 张导出失败\n" + result->errors).c_str(),
                        L"cqdslight", MB_OK | MB_ICONWARNING);
        paint();
        if (closing)
            DestroyWindow(h);
        else
            SetTimer(h, 2, 15000, nullptr);
        return 0;
    }
    case WM_CLOSE:
        if (modal)
            act(Cancel);
        else if (busy()) {
            if (!running || MessageBoxW(h, L"完成当前照片后停止并退出？", L"cqdslight", MB_YESNO) == IDYES) {
                stop = true;
                closing = true;
            }
        } else
            DestroyWindow(h);
        return 0;
    case WM_DESTROY:
        DeleteObject(editFont);
        DeleteObject(editBG);
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(h, m, wp, lp);
}
int gui(HINSTANCE inst, int show, int argc, wchar_t **argv) {
    preferences(opt);
    favorite = opt.adj;
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.hIcon = LoadIconW(inst, MAKEINTRESOURCEW(1));
    wc.lpszClassName = L"cqdslight.Main";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);
    RECT screen{};
    SystemParametersInfoW(SPI_GETWORKAREA, 0, &screen, 0);
    dpi = GetDpiForSystem() / 96.f;
    int width = std::min(px(1210), int(screen.right - screen.left) - 32),
        height = std::min(px(810), int(screen.bottom - screen.top) - 24);
    auto h =
        CreateWindowExW(0, wc.lpszClassName, L"cqdslight", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN,
                        (screen.left + screen.right - width) / 2, (screen.top + screen.bottom - height) / 2,
                        width, height, nullptr, nullptr, inst, nullptr);
    if (!h)
        return 4;
    if (argc > 1)
        openFiles(Paths(argv + 1, argv + argc));
    if (!busy())
        selectFile(0);
    ShowWindow(h, show);
    UpdateWindow(h);
    MSG msg{};
    while (GetMessageW(&msg, nullptr, 0, 0) > 0) {
        if (msg.message == WM_KEYDOWN) {
            if (modal && (msg.wParam == VK_ESCAPE || msg.wParam == VK_RETURN)) {
                act(msg.wParam == VK_RETURN ? Go : Cancel);
                continue;
            }
            if (!modal && msg.hwnd == h) {
                if (GetKeyState(VK_CONTROL) & 0x8000) {
                    if (msg.wParam == 'O')
                        act(Open);
                    if (msg.wParam == 'E')
                        act(ExportAll);
                    if (msg.wParam == 'K')
                        act(Chart);
                    if (msg.wParam == 'B')
                        act(ChangeMode, (mode + 1) % 3);
                }
                if (msg.wParam == VK_LEFT)
                    act(Prev);
                if (msg.wParam == VK_RIGHT)
                    act(Next);
                if (msg.wParam == VK_F1)
                    act(Guide);
            }
        }
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    if (worker.joinable())
        worker.join();
    return 0;
}
} // namespace
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int show) {
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ULONG_PTR token{};
    gd::GdiplusStartupInput startup;
    if (gd::GdiplusStartup(&token, &startup, nullptr) != gd::Ok)
        return 5;
    int argc = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    int result = argc > 1 && (wstring(argv[1]) == L"--convert" || wstring(argv[1]) == L"--chart")
                     ? command(argc, argv)
                     : gui(inst, show, argc, argv);
    LocalFree(argv);
    gd::GdiplusShutdown(token);
    CoUninitialize();
    return result;
}
