import Foundation

enum Destination: String, CaseIterable {
    case beside, subfolder, custom
    var title: String {
        switch self {
        case .beside: return "源文件夹"
        case .subfolder: return "在源文件夹下新建文件夹"
        case .custom: return "自定义位置"
        }
    }
    var icon: String {
        switch self {
        case .beside: return "folder"
        case .subfolder: return "folder.badge.plus"
        case .custom: return "folder.badge.gearshape"
        }
    }
}
struct ExportRequest: Identifiable {
    let id = UUID()
    let urls:[URL]
    let sample:Bool
    let sheet:Bool
}
struct ExportLocation:Sendable {
    var destination:Destination = .subfolder
    var folderName = "cqdslight"
    var custom:URL = FileManager.default.urls(for:.picturesDirectory,in:.userDomainMask)[0]
    var name:String { folderName.trimmingCharacters(in:.whitespacesAndNewlines) }
    var validation:String? {
        if destination == .subfolder {
            if name.isEmpty {return "请填写文件夹名称。"}
            if [".",".."].contains(name) || name.contains("/") || name.contains(":") || name.hasPrefix(".") ||
                name.utf8.count > 255 || name.rangeOfCharacter(from:.controlCharacters) != nil {
                return "请输入有效的单个文件夹名称，不能以点开头或含有 / 和冒号。"
            }
        }
        if destination == .custom && !FileManager.default.fileExists(atPath:custom.path) {
            return "这个位置已不可用，请重新选择。"
        }
        return nil
    }
    func directory(for source:URL, sample:Bool) -> URL {
        let base = sample ? FileManager.default.urls(for:.picturesDirectory,in:.userDomainMask)[0] : source.deletingLastPathComponent()
        switch destination {
        case .beside: return base
        case .subfolder: return base.appendingPathComponent(name,isDirectory:true)
        case .custom: return custom
        }
    }
    func prepare(for source:URL,sample:Bool) throws -> URL {
        if let problem = validation { throw PhotoError(problem) }
        let dir = directory(for:source,sample:sample)
        let fm = FileManager.default
        if destination == .subfolder {
            if (try? dir.resourceValues(forKeys:[.isSymbolicLinkKey]).isSymbolicLink) == true {
                throw PhotoError("该名称已被符号链接占用，请换一个文件夹名。")
            }
            try fm.createDirectory(at:dir,withIntermediateDirectories:true)
        }
        var isDir:ObjCBool = false
        guard fm.fileExists(atPath:dir.path,isDirectory:&isDir),isDir.boolValue,fm.isWritableFile(atPath:dir.path)
        else {throw PhotoError("无法写入 \(dir.path)，请选择其他位置。")}
        return dir
    }
    static func load() -> ExportLocation {
        let d = UserDefaults.standard
        var value = ExportLocation()
        value.destination = Destination(rawValue:d.string(forKey:"outputMode") ?? "") ?? .subfolder
        value.folderName = d.string(forKey:"outputName") ?? value.folderName
        value.custom = d.url(forKey:"directory") ?? value.custom
        return value
    }
    func save() {
        let d = UserDefaults.standard
        d.set(destination.rawValue,forKey:"outputMode")
        if destination == .subfolder { d.set(name,forKey:"outputName") }
        if destination == .custom { d.set(custom,forKey:"directory") }
    }
}
