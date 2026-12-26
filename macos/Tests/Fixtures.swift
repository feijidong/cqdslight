import CoreImage
import ImageIO
import Foundation
let folder = URL(fileURLWithPath:CommandLine.arguments[1])
func file(_ name:String) -> URL {folder.appendingPathComponent(name)}
let url = URL(fileURLWithPath:"Assets/Sample.jpg")
let ctx = CIContext()
let sdr = CIImage(contentsOf:url)!
let rgb = CGColorSpace(name:CGColorSpace.sRGB)!
let pq = CGColorSpace(name:CGColorSpace.itur_2100_PQ)!
let hdr = sdr.applyingFilter("CIExposureAdjust",parameters:["inputEV":1.6])
try ctx.writeHEIF10Representation(of:hdr,to:file("PQ.heic"),colorSpace:pq)
try ctx.writeJPEGRepresentation(of:sdr,to:file("gain.jpg"),colorSpace:rgb,options:[.hdrImage:hdr])
let rotated = CGImageDestinationCreateWithURL(file("rotated.jpg") as CFURL,"public.jpeg" as CFString,1,nil)!
CGImageDestinationAddImageFromSource(rotated,CGImageSourceCreateWithURL(url as CFURL,nil)!,0,[kCGImagePropertyOrientation:6] as CFDictionary)
precondition(CGImageDestinationFinalize(rotated))
let p3 = CGColorSpace(name:CGColorSpace.displayP3)!
try ctx.writeTIFFRepresentation(of:sdr,to:file("p3.tif"),format:.RGBA16,colorSpace:p3)
let spaced = sdr.composited(over:CIImage.clear.cropped(to:sdr.extent.insetBy(dx:-40,dy:-40)))
try ctx.writePNGRepresentation(of:spaced,to:file("alpha.png"),format:.RGBA8,colorSpace:rgb)
