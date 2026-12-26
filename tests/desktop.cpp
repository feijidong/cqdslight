// Runs in an isolated QA account, with a scratch directory given as its only argument.
#define wWinMain productionEntry
#include "../windows/main.cpp"
#undef wWinMain
void capture(const fs::path &p) {
    gd::Bitmap bmp(W, H, PixelFormat32bppPARGB);
    {
        Canvas c(&bmp, 1);
        draw(c);
        if (modal && choice.location == 1)
            c.label(choice.name, (W - 494) / 2 + 81, (H - 426) / 2 + 192, 374, 24, 15);
    }
    CLSID codec;
    CLSIDFromString(L"{557CF406-1A04-11D3-9A73-0000F81EF32E}", &codec);
    if (bmp.Save(p.c_str(), &codec, nullptr) != gd::Ok)
        ExitProcess(10);
}
void waitForJob() {
    MSG msg{};
    while (busy() && GetMessageW(&msg, nullptr, 0, 0) > 0) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
}
int WINAPI wWinMain(HINSTANCE inst, HINSTANCE, PWSTR, int) {
    int n = 0;
    auto argv = CommandLineToArgvW(GetCommandLineW(), &n);
    if (n != 2)
        return 1;
    auto path = fs::path(argv[1]);
    LocalFree(argv);
    if (!fs::create_directory(path))
        return 2;
    CoInitializeEx(nullptr, COINIT_APARTMENTTHREADED);
    ULONG_PTR token{};
    gd::GdiplusStartupInput startup;
    gd::GdiplusStartup(&token, &startup, nullptr);
    WNDCLASSW wc{};
    wc.lpfnWndProc = proc;
    wc.hInstance = inst;
    wc.lpszClassName = L"cqdslight.QA";
    RegisterClassW(&wc);
    auto h = CreateWindowExW(0, wc.lpszClassName, L"QA", WS_OVERLAPPEDWINDOW | WS_CLIPCHILDREN, 0, 0, 1200,
                             800, nullptr, nullptr, inst, nullptr);
    if (!h || !edit)
        return 3;
    W = 1200;
    H = 762;
    selectFile(0);
    waitForJob();
    if (!frame.w)
        return 4;
    capture(path / "main.png");
    act(ExportAll);
    capture(path / "save.png");
    act(Cancel);
    act(SetPreset, 3);
    if (opt.adj != presets[3])
        return 5;
    auto input = path / L"照片.jpg";
    encode(before, input, false);
    auto group = path / L"合集";
    fs::create_directory(group);
    fs::copy_file(input, group / input.filename());
    openFiles({input, group / input.filename()});
    waitForJob();
    act(Next);
    waitForJob();
    if (indexNow != 1 || !frame.w)
        return 6;
    act(ExportAll);
    act(Where, 1);
    SetWindowTextW(edit, L"手机成片");
    act(Go);
    waitForJob();
    if (!fs::exists(path / L"手机成片/照片-手机.jpg") || !fs::exists(group / L"手机成片/照片-手机.jpg"))
        return 7;
    act(ExportOne);
    act(Where, 0);
    act(Go);
    waitForJob();
    if (!fs::exists(group / L"照片-手机.jpg"))
        return 8;
    act(Format, 1);
    act(ExportAll);
    act(Where, 2);
    choice.other = path;
    act(Go);
    waitForJob();
    if (!fs::exists(path / L"照片-手机-2.png"))
        return 9;
    act(Chart);
    act(Go);
    waitForJob();
    if (!fs::exists(path / L"照片-手机对照.jpg"))
        return 11;
    DestroyWindow(h);
    gd::GdiplusShutdown(token);
    CoUninitialize();
    return 0;
}
