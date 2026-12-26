import SwiftUI

struct ExportView:View {
    @ObservedObject var s:Studio
    let request:ExportRequest
    @State private var location = ExportLocation.load()
    @Environment(\.dismiss) private var dismiss
    var count:Int { Set(request.urls.map { $0.deletingLastPathComponent() }).count }
    var hint:String {
        if request.sample { return "内置示例以系统「图片」文件夹为源位置。" }
        if count > 1 { return "照片来自 \(count) 个文件夹。选前两项将按各自的源位置分别保存。" }
        return request.sheet ? "导出一张含 A–D 四档效果的 JPEG，方便在手机相册里选择亮度。" : "导出 \(request.urls.count) 张原尺寸照片  ·  \(s.format.rawValue)  ·  sRGB  ·  SDR"
    }
    var pathText:String {
        guard let url = request.urls.first else {return ""}
        let dir = location.directory(for:url,sample:request.sample)
        return (dir.path as NSString).abbreviatingWithTildeInPath + (count>1 && location.destination != .custom ? " 等 \(count) 处" : "")
    }
    func choose() {
        let picker = NSOpenPanel()
        picker.canChooseDirectories = true
        picker.canChooseFiles = false
        picker.canCreateDirectories = true
        picker.directoryURL = location.custom
        picker.title = "自定义导出位置"
        picker.prompt = "选择文件夹"
        if picker.runModal() == .OK, let dir = picker.url { location.custom = dir }
    }
    func row(_ option:Destination) -> some View {
        let active = location.destination == option
        return VStack(alignment:.leading,spacing:12) {
            Button { location.destination = option } label: {
                HStack(spacing:12) {
                    Image(systemName:option.icon).frame(width:22).font(.system(size:17)).foregroundStyle(active ? Color.ice : Color.dim)
                    Text(option.title).font(.system(size:14,weight:.medium))
                    Spacer()
                    Image(systemName:active ? "checkmark.circle.fill" : "circle")
                        .font(.system(size:17)).foregroundStyle(active ? Color.ice : Color.dim.opacity(0.6))
                }.frame(height:23).contentShape(Rectangle())
            }.buttonStyle(.plain)
            if active && option == .subfolder {
                HStack {
                    Text("文件夹名").foregroundStyle(Color.dim)
                    TextField("例如 手机成片",text:$location.folderName).textFieldStyle(.roundedBorder)
                }.padding(.leading,34)
                Text("同名文件夹已存在时，照片将保存到其中。").foregroundStyle(Color.dim).font(.callout).padding(.leading,34)
            }
            if active && option == .custom {
                HStack {
                    Text(location.custom.lastPathComponent).lineLimit(1).truncationMode(.middle)
                    Spacer()
                    Button("选择文件夹…") { choose() }
                }.padding(.leading,34)
            }
        }.padding(14)
         .background(active ? Color.ice.opacity(0.065) : .white.opacity(0.045),in:RoundedRectangle(cornerRadius:11))
         .overlay(RoundedRectangle(cornerRadius:11).strokeBorder(active ? Color.ice.opacity(0.6) : .white.opacity(0.06)))
    }
    var body:some View {
        VStack(alignment:.leading,spacing:14) {
            Text(request.sheet ? "保存手机对照图" : "选择导出位置").font(.title2.bold())
            Text(hint).font(.system(size:13)).foregroundStyle(Color.dim)
            VStack(spacing:8) { ForEach(Destination.allCases,id:\.self) { d in row(d) } }
            if let problem = location.validation {
                Text(problem).foregroundStyle(.orange).font(.callout)
            } else {
                HStack(spacing:8) {
                    Text("保存到").foregroundStyle(Color.dim)
                    Text(pathText).lineLimit(1).truncationMode(.middle).help(pathText)
                }.font(.callout)
            }
            Text("自动记住导出位置。同名照片会自动编号，不覆盖原图。").font(.callout).foregroundStyle(Color.dim)
            HStack {
                Spacer()
                Button("取消") { dismiss() }.buttonStyle(ActionStyle()).keyboardShortcut(.cancelAction)
                Button(request.sheet ? "生成对照图" : "导出 \(request.urls.count) 张照片") {
                    location.save()
                    dismiss()
                    s.runExport(urls:request.urls,location:location,sheet:request.sheet)
                }.buttonStyle(ActionStyle(primary:true)).keyboardShortcut(.defaultAction).disabled(location.validation != nil)
            }.padding(.top,4)
        }.padding(25).frame(width:490).background(Color.panel)
    }
}
