import Foundation
import ImageIO
import CoreImage

@main struct Check {
    static func main() throws {
        let dir = URL(fileURLWithPath: CommandLine.arguments[1], isDirectory:true)
        try FileManager.default.createDirectory(at: dir,withIntermediateDirectories:true)
        func file(_ name:String) -> URL {dir.appendingPathComponent(name)}
        let sample = URL(fileURLWithPath:"Assets/Sample.jpg")
        let original = try Engine.load(sample)
        let small = try Engine.load(sample,maxEdge:1450)
        let a = try Engine.process(original,.init(),.png,stats:true)
        let c = try Engine.process(original,Adjustment.presets[2],.jpeg)
        print(original.info)
        try Engine.write(a.image,to:file("A.png"),format:.png)
        try Engine.write(c.image,to:file("C.jpg"),format:.jpeg)
        let ramp = Frame(info:original.info,width:256,height:1,rgba:(0...255).flatMap { value -> [UInt16] in
            let t = UInt16(value*257)
            return [t,t,t,65535]
        })
        var last = 0
        for a in Adjustment.presets {
            let cg = try Engine.process(ramp,a,.png).image
            let data = cg.dataProvider!.data!
            let samples = CFDataGetBytePtr(data)!
            precondition(samples[0] == 0 && samples[1020] == 255 && samples[160] > last)
            for j in 1..<256 { precondition(samples[j*4] >= samples[j*4-4]) }
            last = Int(samples[160])
        }
        let sheet = try Engine.contactSheet(small)
        try Engine.write(sheet,to:file("AC.jpg"),format:.jpeg)
        let readback = try Engine.load(file("C.jpg"))
        print(readback.info)
        precondition(readback.info.profile.contains("sRGB") && readback.width == original.width && readback.height == original.height)
        precondition(a.histogram.count == 3)
        do {
            try Engine.write(c.image,to:file("A.png"),format:.jpeg)
            fatalError("overwrite")
        } catch { print("Overwrite prevented") }
        for arg in CommandLine.arguments.dropFirst(2) {
            let url = URL(fileURLWithPath:arg)
            let frame = try Engine.load(url,maxEdge:4000)
            print(frame.info)
            if url.lastPathComponent == "rotated.jpg" { precondition(frame.info.width == 1467 && frame.info.height == 2200) }
            if url.lastPathComponent == "gain.jpg" { precondition(frame.info.range == "HDR 增益图") }
            if url.lastPathComponent == "PQ.heic" { precondition(frame.info.range == "HDR") }
            for f in Output.allCases {
                let dest = file(url.lastPathComponent+"."+f.ext)
                try Engine.write(Engine.process(frame,.init(),f).image,to:dest,format:f)
                let converted = try Engine.load(dest,maxEdge:4000)
                precondition(converted.info.profile.hasPrefix("sRGB") && converted.info.range == "SDR 解码")
                precondition(converted.width == frame.width && converted.height == frame.height)
                if url.lastPathComponent == "alpha.png" {
                    precondition(converted.rgba[3] == (f == .png ? 0 : 65535))
                }
            }
        }
    }
}
