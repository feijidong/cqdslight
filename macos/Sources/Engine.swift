import Foundation
import CoreImage
import ImageIO
import UniformTypeIdentifiers
import CoreText

struct Adjustment: Equatable, Codable, Sendable {
    var ev: Double = 0
    var shadows: Int = 0
    static let presets = [Adjustment(), Adjustment(ev: 0.20, shadows: 5),
                          Adjustment(ev: 0.40, shadows: 10), Adjustment(ev: 0.70, shadows: 15)]
    static let names = ["仅转换", "轻微", "标准", "加强"]
    static let letters = ["A", "B", "C", "D"]
    var evText: String { String(format: "%@%.2f EV", ev > 0 ? "+" : "", ev) }
    var index: Int? { Self.presets.firstIndex(of: self) }
}

enum Output: String, CaseIterable, Sendable {
    case jpeg = "JPEG", png = "PNG"
    var type: UTType { self == .jpeg ? .jpeg : .png }
    var ext: String { self == .jpeg ? "jpg" : "png" }
}

struct PhotoError: LocalizedError {
    var errorDescription: String?
    init(_ message: String) { errorDescription = message }
}

struct PhotoInfo: Sendable {
    let width: Int, height: Int
    let profile: String, range: String
    var dimensions: String { "\(width) × \(height)" }
}

struct Frame: Sendable {
    let info: PhotoInfo
    let width: Int, height: Int
    let rgba: [UInt16]
}
struct ResultImage: @unchecked Sendable {
    let image: CGImage
    let histogram: [[Double]]
}

enum Engine {
    static let srgb = CGColorSpace(name: CGColorSpace.sRGB)!
    static let linear = CGColorSpace(name: CGColorSpace.linearSRGB)!
    static let context = CIContext(options: [.workingColorSpace: linear, .cacheIntermediates: false, .highQualityDownsample: true])
    static let formats: [UTType] = [.jpeg, .heic, .heif, .png, .tiff, .webP]

    static func load(_ url: URL, maxEdge: Int? = nil) throws -> Frame {
        guard let source = CGImageSourceCreateWithURL(url as CFURL, nil),
              let props = CGImageSourceCopyPropertiesAtIndex(source, 0, nil) as? [CFString: Any],
              let w = props[kCGImagePropertyPixelWidth] as? Int, let h = props[kCGImagePropertyPixelHeight] as? Int,
              w > 0, h > 0 else { throw PhotoError("无法读取这张照片，请先从修图软件导出为 JPEG、HEIC、PNG 或 TIFF。") }
        guard w <= 65535, h <= 65535, w*h <= 160_000_000 else { throw PhotoError("图像过大，请先缩小到 1.6 亿像素以内，单边不超过 65535 像素。") }
        let profile = (props[kCGImagePropertyProfileName] as? String) ?? "未标记"
        let hasGainMap = maxEdge != nil && (CGImageSourceCopyAuxiliaryDataInfoAtIndex(source, 0, kCGImageAuxiliaryDataTypeHDRGainMap) != nil ||
            CGImageSourceCopyAuxiliaryDataInfoAtIndex(source, 0, kCGImageAuxiliaryDataTypeISOGainMap) != nil)
        let options = [kCGImageSourceDecodeRequest: kCGImageSourceDecodeToSDR] as CFDictionary
        guard let cg = CGImageSourceCreateImageAtIndex(source, 0, options) else { throw PhotoError("解码失败，请检查文件是否完整。") }
        let orientation = (props[kCGImagePropertyOrientation] as? NSNumber)?.int32Value ?? 1
        var ci = CIImage(cgImage: cg, options: [.toneMapHDRtoSDR: true, .expandToHDR: false]).oriented(forExifOrientation: orientation)
        let label = profile.lowercased()
        let isHDR = ["pq", "hlg", "2084", "hdr", "2100"].contains(where: label.contains)
        let info = PhotoInfo(width: Int(ci.extent.width), height: Int(ci.extent.height), profile: profile,
                             range: hasGainMap ? "HDR 增益图" : isHDR ? "HDR" : "SDR 解码")
        if let maxEdge, max(w,h) > maxEdge {
            let factor = CGFloat(maxEdge) / CGFloat(max(w,h))
            ci = ci.samplingLinear().transformed(by: CGAffineTransform(scaleX: factor, y: factor))
        }
        let width = max(1, Int(ci.extent.width.rounded(.down))), height = max(1, Int(ci.extent.height.rounded(.down)))
        var raw = [UInt16](repeating: 0, count: width*height*4)
        raw.withUnsafeMutableBytes { buffer in
            context.render(ci, toBitmap: buffer.baseAddress!, rowBytes: width*8,
                           bounds: CGRect(x: ci.extent.minX, y: ci.extent.minY, width: CGFloat(width), height: CGFloat(height)),
                           format: .RGBA16, colorSpace: linear)
        }
        return Frame(info: info, width: width, height: height, rgba: raw)
    }

    // Linear-light gain rolls off towards the brightest channel to protect highlight detail.
    // All three channels share the same gain so existing RGB ratios are preserved.
    private static let encode: [UInt8] = (0...65535).map {
        let x = Double($0)/65535
        let s = x <= 0.0031308 ? x*12.92 : 1.055*pow(x, 1/2.4)-0.055
        return UInt8(clamping: Int((255*s).rounded()))
    }

    static func process(_ input: Frame, _ setting: Adjustment, _ format: Output, stats: Bool = false) throws -> ResultImage {
        let width = input.width, height = input.height
        let shadow = Float(setting.shadows) * 0.018
        let exposure = exp2(Float(setting.ev))
        let flatten = format == .jpeg
        var bytes = Data(count: width*height*4)
        input.rgba.withUnsafeBufferPointer { raw in
            bytes.withUnsafeMutableBytes { (out: UnsafeMutableRawBufferPointer) in
                encode.withUnsafeBufferPointer { lut in
                    let src = raw.baseAddress!, dest = out.bindMemory(to: UInt8.self).baseAddress!
                    for i in stride(from: 0, to: width*height*4, by: 4) {
                        let alpha = Float(src[i+3]) / 65535
                        let inv = alpha == 0 ? 0 : 1 / Float(src[i+3])
                        let r = Float(src[i])*inv, g = Float(src[i+1])*inv, b = Float(src[i+2])*inv
                        let y = 0.2126*r + 0.7152*g + 0.0722*b
                        let f = max(0, 1 - y)
                        let f2 = f*f, f4 = f2*f2
                        let boost = exposure * (1 + shadow*f4*f4)
                        let gain = boost / (1 + max(0, boost-1)*max(r,g,b))
                        let mul = gain * (flatten ? alpha : 1) * 65535
                        let base = (flatten ? (1-alpha)*65535 : 0) + 0.5
                        let premul: Float = flatten ? 1 : alpha
                        dest[i] = UInt8(clamping: Int(Float(lut[min(65535, Int(r*mul+base))])*premul+0.5))
                        dest[i+1] = UInt8(clamping: Int(Float(lut[min(65535, Int(g*mul+base))])*premul+0.5))
                        dest[i+2] = UInt8(clamping: Int(Float(lut[min(65535, Int(b*mul+base))])*premul+0.5))
                        dest[i+3] = UInt8(clamping: Int(premul*255+0.5))
                    }
                }
            }
        }
        var bins = [[Double]]()
        if stats {
            var hist = Array(repeating: Array(repeating: 0.0, count: 128), count: 3)
            bytes.withUnsafeBytes { (buffer: UnsafeRawBufferPointer) in
                let p = buffer.bindMemory(to: UInt8.self)
                for i in stride(from: 0, to: width*height*4, by: 28) where p[i+3] > 0 {
                    for j in 0..<3 { hist[j][Int(p[i+j])/2] += 1 }
                }
            }
            let peak = max(1,hist.flatMap{$0}.max() ?? 1)
            bins = hist.map { $0.map { sqrt($0/peak) } }
        }
        guard let data = CGDataProvider(data: bytes as CFData),
              let cg = CGImage(width: width, height: height, bitsPerComponent: 8, bitsPerPixel: 32, bytesPerRow: width*4,
                               space: srgb, bitmapInfo: CGBitmapInfo(rawValue: CGImageAlphaInfo.premultipliedLast.rawValue),
                               provider: data, decode: nil, shouldInterpolate: true, intent: .relativeColorimetric)
        else { throw PhotoError("没有足够内存生成图片。") }
        return ResultImage(image: cg, histogram: bins)
    }

    static func write(_ image: CGImage, to url: URL, format: Output, quality: Double = 0.96) throws {
        let temp = url.deletingLastPathComponent().appendingPathComponent(".cqdslight-\(UUID().uuidString).\(format.ext)")
        defer { try? FileManager.default.removeItem(at: temp) }
        guard let target = CGImageDestinationCreateWithURL(temp as CFURL, format.type.identifier as CFString, 1, nil)
        else { throw PhotoError("无法创建文件，请检查文件夹权限。") }
        let props: [CFString:Any] = format == .jpeg ? [kCGImageDestinationLossyCompressionQuality:quality] : [:]
        CGImageDestinationAddImage(target, image, props as CFDictionary)
        guard CGImageDestinationFinalize(target) else { throw PhotoError("无法写入图片，请检查磁盘空间。") }
        try FileManager.default.moveItem(at: temp, to: url)
    }

    static func contactSheet(_ frame: Frame) throws -> CGImage {
        let aspect = CGFloat(frame.width)/CGFloat(frame.height)
        let w: CGFloat = min(1450, max(800, (1600*aspect).rounded()))
        let h: CGFloat = min(1600, max(460, (w/aspect).rounded()))
        let fullW = w*2 + 60, fullH = (h+100)*2 + 150
        guard let ctx = CGContext(data:nil, width:Int(fullW), height:Int(fullH), bitsPerComponent:8, bytesPerRow:0, space:srgb, bitmapInfo:CGImageAlphaInfo.noneSkipLast.rawValue)
        else { throw PhotoError("无法创建对照图。") }
        ctx.setFillColor(red:0.09,green:0.10,blue:0.11,alpha:1)
        ctx.fill(CGRect(x:0,y:0,width:fullW,height:fullH))
        func title(_ s: String, _ x: CGFloat, _ y: CGFloat, _ size: CGFloat, accent: Bool = false) {
            let color = accent ? CGColor(red:0.49,green:0.93,blue:0.82,alpha:1) : CGColor(gray:0.96,alpha:1)
            let attr = NSAttributedString(string:s, attributes:[
                NSAttributedString.Key(kCTFontAttributeName as String): CTFontCreateWithName("PingFangSC-Semibold" as CFString,size,nil),
                NSAttributedString.Key(kCTForegroundColorAttributeName as String): color])
            ctx.textPosition = CGPoint(x:x,y:y)
            CTLineDraw(CTLineCreateWithAttributedString(attr),ctx)
        }
        title("cqdslight    /    手机亮度对照", 30, fullH-83, 54, accent:true)
        for (i,a) in Adjustment.presets.enumerated() {
            let x = 20 + CGFloat(i%2)*(w+20), y = 20 + CGFloat(1-i/2)*(h+100)
            let photo = try process(frame,a,.jpeg).image
            let dw = min(w,h*aspect), dh = dw/aspect
            ctx.draw(photo,in:CGRect(x:x+(w-dw)/2,y:y+94+(h-dh)/2,width:dw,height:dh))
            title(Adjustment.letters[i]+"   "+Adjustment.names[i],x+6,y+30,50,accent:true)
            title(a.evText+"    暗部 +\(a.shadows)",x+310,y+30,39)
        }
        guard let result = ctx.makeImage() else { throw PhotoError("生成对照图失败。") }
        return result
    }
}
