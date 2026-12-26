import Foundation
import AppKit

@main struct BatchCheck {
    @MainActor static func main() async throws {
        let fm = FileManager.default
        let temp = fm.temporaryDirectory.appendingPathComponent(UUID().uuidString,isDirectory:true)
        try fm.createDirectory(at:temp,withIntermediateDirectories:true)
        defer {try? fm.removeItem(at:temp)}
        let files = try ["test 1","测试 2"].map { sub in
            let folder = temp.appendingPathComponent(sub,isDirectory:true)
            try fm.createDirectory(at:folder,withIntermediateDirectories:true)
            let source = folder.appendingPathComponent("同名.jpg")
            try fm.copyItem(at:URL(fileURLWithPath:"Assets/Sample.jpg"),to:source)
            return source
        }
        let studio = Studio()
        studio.open(files)
        let nested = ExportLocation(destination:.subfolder,folderName:"我的成片")
        let root = ExportLocation(destination:.beside)
        let custom = ExportLocation(destination:.custom,custom:temp)
        for value in ["../outside","..","/test","  ","a/b",".hidden"] {
            precondition(ExportLocation(folderName:value).validation != nil)
        }
        for location in [nested,root,custom,nested] {
            studio.runExport(urls:files,location:location,sheet:false)
            while studio.busy { try await Task.sleep(nanoseconds:100_000_000) }
            precondition(studio.error == nil && studio.exported.count == files.count)
            for (url,out) in zip(files,studio.exported) {
                let expected = location.directory(for:url,sample:false).standardizedFileURL.path
                precondition(out.deletingLastPathComponent().standardizedFileURL.path == expected)
                let info = try Engine.load(out,maxEdge:600).info
                precondition(info.width == 2200 && info.height == 1467)
                print(out.path.replacingOccurrences(of:temp.path,with:""))
            }
        }
        let check = try Data(contentsOf:URL(fileURLWithPath:"Assets/Sample.jpg"))
        for url in files {
            let bytes = try Data(contentsOf:url)
            precondition(check == bytes)
        }
        print("Batch OK")
    }
}
