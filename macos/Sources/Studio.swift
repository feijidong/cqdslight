import SwiftUI
import UniformTypeIdentifiers

enum PreviewMode: Int, CaseIterable {
    case original, split, edited
    var name: String { ["原图","对比","效果"][rawValue] }
    var icon: String { ["photo","rectangle.split.2x1","photo.badge.checkmark"][rawValue] }
}

@MainActor final class Studio: ObservableObject {
    @Published var files = [URL]()
    @Published var index = 0
    @Published var sample = true
    @Published var info: PhotoInfo?
    @Published var before: CGImage?
    @Published var after: ResultImage?
    @Published var preset = Adjustment.presets[2] { didSet { if oldValue != preset { refresh() } } }
    @Published var format = Output.jpeg { didSet { if oldValue != format { before = nil; refresh(original:true) } } }
    @Published var mode = PreviewMode.split
    @Published var saved: Adjustment?
    @Published var help = false
    @Published var loading = false
    @Published var request: ExportRequest?
    @Published var busy = false
    @Published var progress = 0
    @Published var total = 0
    @Published var error: String?
    @Published var notice = ""
    @Published var exported = [URL]()
    var current: URL? { files.indices.contains(index) ? files[index] : nil }
    var name: String { sample ? "山间湖畔.jpg" : (current?.lastPathComponent ?? "") }
    private let worker = DispatchQueue(label:"photo.preview",qos:.userInitiated)
    private var frame: Frame?
    private var version = 0, revision = 0
    private var pending: DispatchWorkItem?
    private var toastID = 0
    private var exportJob: Task<Void,Never>?
    init() {
        if let data = UserDefaults.standard.data(forKey:"phone"),
           let a = try? JSONDecoder().decode(Adjustment.self,from:data), (-0.5...1.5).contains(a.ev), (0...40).contains(a.shadows) {
            preset = a
            saved = a
        }
    }
    func start() {
        if files.isEmpty, let demo = Bundle.main.url(forResource:"Sample",withExtension:"jpg") { open([demo],sample:true) }
    }
    func remember() {
        saved = preset
        UserDefaults.standard.set(try? JSONEncoder().encode(preset),forKey:"phone")
        toast("已保存，今后启动时自动使用")
    }
    func toast(_ text:String, urls:[URL] = []) {
        toastID += 1
        let id = toastID
        exported = urls
        notice = text
        DispatchQueue.main.asyncAfter(deadline: .now() + (urls.isEmpty ? 3 : 12)) { [weak self] in
            if self?.toastID == id { self?.notice = "" }
        }
    }
    func choose() {
        guard !busy, request == nil, !help else { return }
        let picker = NSOpenPanel()
        picker.title = "选择修好的照片"
        picker.prompt = "导入"
        picker.allowedContentTypes = Engine.formats
        picker.allowsMultipleSelection = true
        if picker.runModal() == .OK { open(picker.urls) }
    }
    func open(_ urls:[URL],sample:Bool = false) {
        guard !busy, request == nil, !urls.isEmpty else {return}
        let accepted = urls.filter { url in
            guard let type = UTType(filenameExtension:url.pathExtension) else { return false }
            return Engine.formats.contains {type.conforms(to:$0)}
        }
        guard !accepted.isEmpty else { error = "请选择 JPEG、HEIC、PNG、TIFF 或 WebP 图片。"; return }
        notice = ""
        if accepted.count != urls.count { toast("已跳过 \(urls.count-accepted.count) 个不支持的文件") }
        files = accepted
        self.sample = sample
        select(0)
    }
    func select(_ i:Int) {
        guard !busy, files.indices.contains(i) else {return}
        index = i
        version += 1
        let id = version
        let url = files[i]
        frame = nil
        info = nil
        before = nil
        after = nil
        pending?.cancel()
        loading = true
        worker.async {
            let result = Result {try autoreleasepool { try Engine.load(url,maxEdge:2000) } }
            DispatchQueue.main.async {
                guard self.version == id else {return}
                switch result {
                case .success(let f):
                    self.frame = f
                    self.info = f.info
                    self.refresh(original:true)
                case .failure(let e):
                    self.loading = false
                    self.error = e.localizedDescription
                }
            }
        }
    }
    func refresh(original:Bool = false) {
        guard let frame else {return}
        pending?.cancel()
        revision += 1
        let id = version, rev = revision, settings = preset, output = format
        let needsBase = original || before == nil
        let item = DispatchWorkItem {
            let result = Result {try autoreleasepool { () -> (CGImage?,ResultImage) in
                let base = needsBase ? try Engine.process(frame,Adjustment(),output).image : nil
                return (base,try Engine.process(frame,settings,output,stats:true))
            }}
            DispatchQueue.main.async {
                guard self.version == id, self.revision == rev else {return}
                self.loading = false
                do {
                    let (base,r) = try result.get()
                    if let base { self.before = base }
                    self.after = r
                } catch { self.error = error.localizedDescription }
            }
        }
        pending = item
        worker.asyncAfter(deadline:.now() + (needsBase ? 0 : 0.028),execute:item)
    }
    func export(sheet:Bool = false, all:Bool = false) {
        guard !busy, request == nil, !help, let current, (all || frame != nil) else { return }
        request = ExportRequest(urls:all ? files : [current],sample:sample,sheet:sheet)
    }
    func cancel() { exportJob?.cancel() }
    func runExport(urls:[URL],location:ExportLocation,sheet:Bool) {
        let settings = preset, output = sheet ? Output.jpeg : format, demo = sample
        busy = true
        notice = ""
        progress = 0
        total = urls.count
        exportJob = Task {
            var success = [URL](), failures = [String]()
            for (i,url) in urls.enumerated() {
                if Task.isCancelled { break }
                let result = await Task.detached(priority:.userInitiated) {
                    Result { try autoreleasepool { () throws -> URL in
                        let dir = try location.prepare(for:url,sample:demo)
                        let frame = try Engine.load(url,maxEdge:sheet ? 1800 : nil)
                        let image = sheet ? try Engine.contactSheet(frame) : try Engine.process(frame,settings,output).image
                        let base = (demo ? "山间湖畔" : url.deletingPathExtension().lastPathComponent) + (sheet ? "-手机对照" : "-手机")
                        var dest = dir.appendingPathComponent(base).appendingPathExtension(output.ext)
                        var n = 2
                        while FileManager.default.fileExists(atPath:dest.path) {
                            dest = dir.appendingPathComponent("\(base)-\(n)").appendingPathExtension(output.ext)
                            n += 1
                        }
                        try Engine.write(image,to:dest,format:output)
                        return dest
                    }}
                }.value
                switch result {
                case .success(let u): success.append(u)
                case .failure(let e): failures.append("\(url.lastPathComponent)  \(e.localizedDescription)")
                }
                progress = i+1
            }
            busy = false
            if !success.isEmpty {
                toast(sheet ? "对照图已保存，用隔空投送传到手机查看" : "已导出 \(success.count) 张照片" + (Task.isCancelled ? "，其余已取消" : ""),urls:success)
                #if !TESTING
                NSWorkspace.shared.activateFileViewerSelecting(Array(success.prefix(1)))
                #endif
            }
            if !failures.isEmpty { error = "\(failures.count) 张未导出\n" + failures.prefix(5).joined(separator:"\n") }
            exportJob = nil
        }
    }
}
