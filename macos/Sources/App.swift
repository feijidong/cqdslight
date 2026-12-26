import SwiftUI

struct Guide:View {
    @Environment(\.dismiss) var dismiss
    let tips = [
        ("photo.on.rectangle","导入修好的成片","从 Pixelmator Pro 或 Photoshop 导出带色彩配置的图片。可多选，当前设置会用于整批照片。"),
        ("iphone.gen3","在自己的手机上选一档","点「生成手机对照图」，用隔空投送传原文件到手机，在系统相册里打开。尽量让两块屏幕的白色看起来一样亮，暂时关掉自动亮度、原彩和夜览。"),
        ("sun.max","对照 Mac 上的原照片","选与 Mac 最接近的 A–D 档。A 只做色彩和动态范围转换，B 到 D 逐步提亮。也可以微调滑杆，点「设为我的默认值」。"),
        ("square.and.arrow.up","导出手机副本","可保存到源文件夹、源文件夹下的子文件夹或自定义位置。按原尺寸保存为 8 位 sRGB、SDR。JPEG 将透明区域填白，PNG 保留透明。不会复制位置或其他原始 EXIF 信息，也不会覆盖原图。")
    ]
    var body:some View {
        VStack(alignment:.leading,spacing:19) {
            Text("让手机上的亮度更接近 Mac").font(.title2.bold())
            ForEach(tips.indices,id:\.self) { i in
                HStack(alignment:.top,spacing:14) {
                    Image(systemName:tips[i].0).font(.system(size:19)).foregroundStyle(Color.ice).frame(width:26)
                    VStack(alignment:.leading,spacing:5) {
                        Text(tips[i].1).font(.headline)
                        Text(tips[i].2).foregroundStyle(Color.dim).fixedSize(horizontal:false,vertical:true).lineSpacing(3)
                    }
                }
            }
            Divider()
            Text("预览中的「原图」是原文件的 SDR 版本。HDR 的高光和广色域颜色可能变化。屏幕亮度、环境光、相册和社交平台压缩都会影响显示。此工具无法自动测量另一块屏幕。").font(.callout).foregroundStyle(Color.dim).lineSpacing(3).fixedSize(horizontal:false,vertical:true)
            HStack { Spacer(); Button("知道了") { dismiss() }.buttonStyle(ActionStyle(primary:true)).keyboardShortcut(.defaultAction) }
        }.padding(28).frame(width:500).background(Color.panel)
    }
}

struct RootView:View {
    @ObservedObject var s:Studio
    @State private var dropping = false
    var body:some View {
        ZStack {
            VStack(spacing:0) {
                TitleBar(s:s)
                Rectangle().fill(Color.line).frame(height:1)
                HStack(spacing:0) {
                    PreviewArea(s:s)
                    Rectangle().fill(Color.line).frame(width:1)
                    Inspector(s:s)
                }
            }.disabled(s.busy)
            if dropping {
                RoundedRectangle(cornerRadius:16).fill(Color.ice.opacity(0.08))
                    .overlay(RoundedRectangle(cornerRadius:16).strokeBorder(Color.ice,lineWidth:3))
                    .overlay(Text("松开以导入照片").font(.title3).padding(16).background(.black.opacity(0.8),in:Capsule())).padding(6)
                    .allowsHitTesting(false)
            }
            if s.busy {
                Color.black.opacity(0.45)
                VStack(spacing:15) {
                    ProgressView().controlSize(.small)
                    Text("正在导出  \(min(s.progress+1,s.total)) / \(s.total)")
                    if s.total > 1 { Button("完成当前后停止") { s.cancel() } }
                }.padding(28).background(Color.panel,in:RoundedRectangle(cornerRadius:14))
            }
        }.ignoresSafeArea().preferredColorScheme(.dark).tint(Color.ice)
        .dropDestination(for:URL.self) { urls,_ in
            guard !s.busy else {return false}
            s.open(urls.filter(\.isFileURL)); return true
        } isTargeted: { dropping = $0 }
        .sheet(item:$s.request) { req in ExportView(s:s,request:req) }
        .sheet(isPresented:$s.help) { Guide() }
        .alert("cqdslight",isPresented:Binding(get:{s.error != nil},set:{ if !$0 {s.error=nil} })) {
            Button("好") { s.error = nil }
        } message: {Text(s.error ?? "")}
    }
}

@main @MainActor class App: NSObject,NSApplicationDelegate,NSWindowDelegate {
    static let delegate = App()
    let studio = Studio()
    var window:NSWindow!
    static func main() {
        let app = NSApplication.shared
        app.setActivationPolicy(.regular)
        app.delegate = delegate
        app.run()
    }
    func applicationDidFinishLaunching(_ note:Notification) {
        NSApp.appearance = NSAppearance(named:.darkAqua)
        makeMenu()
        let screen = NSScreen.main?.visibleFrame.size ?? NSSize(width:1280,height:820)
        let rect = NSRect(x:0,y:0,width:max(920,min(1210,screen.width-56)),height:max(620,min(776,screen.height-42)))
        window = NSWindow(contentRect:rect,styleMask:[.titled,.closable,.resizable,.miniaturizable,.fullSizeContentView],backing:.buffered,defer:false)
        window.title = "cqdslight"
        window.titlebarAppearsTransparent = true
        window.titleVisibility = .hidden
        window.isReleasedWhenClosed = false
        window.minSize = NSSize(width:920,height:610)
        window.backgroundColor = NSColor(white:0.13,alpha:1)
        let host = NSHostingView(rootView:RootView(s:studio))
        host.sizingOptions = []
        host.safeAreaRegions = []
        window.contentView = host
        window.delegate = self
        window.center()
        window.makeKeyAndOrderFront(nil)
        NSApp.activate(ignoringOtherApps:true)
        studio.start()
        #if DIAGNOSTICS
        if let path = ProcessInfo.processInfo.environment["CQDSLIGHT_CAPTURE"] {
            DispatchQueue.main.asyncAfter(deadline:.now()+1.6) { [self] in
                if let rep = host.bitmapImageRepForCachingDisplay(in:host.bounds) {
                    host.cacheDisplay(in:host.bounds,to:rep)
                    try? rep.representation(using:.png,properties:[:])?.write(to:URL(fileURLWithPath:path))
                }
                if let dir = ProcessInfo.processInfo.environment["CQDSLIGHT_TEST_EXPORT"] {
                    studio.runExport(urls:studio.files,location:ExportLocation(destination:.custom,custom:URL(fileURLWithPath:dir)),sheet:false)
                    DispatchQueue.main.asyncAfter(deadline:.now()+3) { NSApp.terminate(nil) }
                } else {NSApp.terminate(nil)}
            }
        }
        #endif
    }
    func application(_ sender:NSApplication,open urls:[URL]) { studio.open(urls) }
    func applicationShouldTerminateAfterLastWindowClosed(_ sender:NSApplication)->Bool { true }
    func windowShouldClose(_ sender:NSWindow)->Bool { !studio.busy }
    func applicationShouldTerminate(_ sender:NSApplication) -> NSApplication.TerminateReply {
        if studio.busy { NSSound.beep(); return .terminateCancel }
        return .terminateNow
    }
    @objc func choose() { studio.choose() }
    @objc func save() { studio.export(all:studio.files.count>1) }
    @objc func chart() { studio.export(sheet:true) }
    @objc func guide() { if !studio.busy && studio.request == nil {studio.help = true} }
    @objc func cycle() { studio.mode = PreviewMode(rawValue:(studio.mode.rawValue+1)%3)! }
    func makeMenu() {
        let menu = NSMenu()
        func sub(_ name:String) -> NSMenu {
            let item = NSMenuItem()
            let child = NSMenu(title:name)
            menu.addItem(item)
            item.submenu = child
            return child
        }
        let app = sub("cqdslight")
        app.addItem(withTitle:"关于cqdslight",action:#selector(NSApplication.orderFrontStandardAboutPanel(_:)),keyEquivalent:"")
        app.addItem(.separator())
        app.addItem(withTitle:"隐藏cqdslight",action:#selector(NSApplication.hide(_:)),keyEquivalent:"h")
        app.addItem(withTitle:"退出cqdslight",action:#selector(NSApplication.terminate(_:)),keyEquivalent:"q")
        let file = sub("文件")
        file.addItem(withTitle:"导入照片…",action:#selector(choose),keyEquivalent:"o").target = self
        file.addItem(withTitle:"生成手机对照图…",action:#selector(chart),keyEquivalent:"k").target = self
        file.addItem(withTitle:"导出照片…",action:#selector(save),keyEquivalent:"e").target = self
        file.addItem(.separator())
        file.addItem(withTitle:"关闭窗口",action:#selector(NSWindow.performClose(_:)),keyEquivalent:"w")
        let edit = sub("编辑")
        for (title,sel,key) in [("剪切","cut:","x"),("复制","copy:","c"),("粘贴","paste:","v"),("全选","selectAll:","a")] {
            edit.addItem(withTitle:title,action:Selector(sel),keyEquivalent:key)
        }
        let view = sub("显示")
        view.addItem(withTitle:"切换预览模式",action:#selector(cycle),keyEquivalent:"b").target = self
        view.addItem(withTitle:"最小化",action:#selector(NSWindow.miniaturize(_:)),keyEquivalent:"m")
        let help = sub("帮助")
        help.addItem(withTitle:"怎样校准手机亮度？",action:#selector(guide),keyEquivalent:"?").target = self
        NSApp.mainMenu = menu
    }
}
