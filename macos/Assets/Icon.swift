import AppKit

func color(_ hex:Int, _ alpha:CGFloat = 1) -> CGColor {
    CGColor(srgbRed:CGFloat(hex>>16)/255, green:CGFloat((hex>>8)&255)/255, blue:CGFloat(hex&255)/255, alpha:alpha)
}
let space = CGColorSpace(name: CGColorSpace.sRGB)!
let c = CGContext(data:nil,width:1024,height:1024,bitsPerComponent:8,bytesPerRow:0,space:space,bitmapInfo:CGImageAlphaInfo.premultipliedLast.rawValue)!
let rect = CGRect(x:100,y:100,width:824,height:824)
let tile = CGPath(roundedRect:rect,cornerWidth:186,cornerHeight:186,transform:nil)
func gradient(_ colors:[Int],_ start:CGPoint,_ end:CGPoint) {
    let grad = CGGradient(colorsSpace:space,colors:colors.map{color($0)} as CFArray,locations:nil)!
    c.drawLinearGradient(grad,start:start,end:end,options:[.drawsBeforeStartLocation,.drawsAfterEndLocation])
}
c.saveGState()
c.setShadow(offset:CGSize(width:0,height:-12),blur:25,color:color(0x000000,0.32))
c.addPath(tile)
c.setFillColor(color(0x16353b))
c.fillPath()
c.restoreGState()
c.addPath(tile)
c.clip()
gradient([0x0a2234,0x106772,0x55e5c5],CGPoint(x:512,y:930),CGPoint(x:512,y:360))
let center = CGPoint(x:512,y:455)
c.drawRadialGradient(CGGradient(colorsSpace:space,colors:[color(0xbcffcb),color(0x7affd9,0)] as CFArray,locations:nil)!,startCenter:center,startRadius:130,endCenter:center,endRadius:510,options:[])
c.setLineCap(.round)
for i in 0...6 {
    let a = Double(i)*Double.pi/8 + Double.pi/8
    c.setLineWidth(29)
    c.setStrokeColor(color(0xd6fff3,0.95))
    c.move(to:CGPoint(x:512+251*cos(a),y:455+251*sin(a)))
    c.addLine(to:CGPoint(x:512+312*cos(a),y:455+312*sin(a)))
    c.strokePath()
}
c.saveGState()
c.addEllipse(in:CGRect(x:317,y:260,width:390,height:390))
c.clip()
gradient([0xfffff3,0xfff5ae],CGPoint(x:512,y:650),CGPoint(x:512,y:430))
c.restoreGState()
c.move(to:CGPoint(x:90,y:552))
c.addCurve(to:CGPoint(x:968,y:410),control1:CGPoint(x:380,y:552),control2:CGPoint(x:510,y:260))
c.addLine(to:CGPoint(x:968,y:80))
c.addLine(to:CGPoint(x:90,y:80))
c.closePath()
c.saveGState()
c.clip()
gradient([0x08998d,0x144759],CGPoint(x:160,y:544),CGPoint(x:410,y:230))
c.restoreGState()
c.move(to:CGPoint(x:950,y:553))
c.addCurve(to:CGPoint(x:88,y:361),control1:CGPoint(x:629,y:568),control2:CGPoint(x:430,y:239))
c.addLine(to:CGPoint(x:88,y:60))
c.addLine(to:CGPoint(x:950,y:60))
c.closePath()
c.saveGState()
c.clip()
gradient([0x85f6d2,0x28baaf,0x056077],CGPoint(x:540,y:530),CGPoint(x:690,y:100))
c.restoreGState()
c.addPath(tile)
c.setStrokeColor(color(0xffffff,0.22))
c.setLineWidth(6)
c.strokePath()
let rep = NSBitmapImageRep(cgImage:c.makeImage()!)
try rep.representation(using:.png,properties:[:])!.write(to:URL(fileURLWithPath:CommandLine.arguments[1]))
