import SwiftUI
import UniformTypeIdentifiers

extension Color {
    static let ice = Color(red:0.47,green:0.91,blue:0.79)
    static let panel = Color(white:0.133)
    static let dim = Color(white:0.675)
    static let line = Color.white.opacity(0.085)
    static let well = Color(white:0.087)
}

struct ActionStyle: ButtonStyle {
    var primary = false
    @Environment(\.isEnabled) var enabled
    func makeBody(configuration c: Configuration) -> some View {
        c.label.font(.system(size:13,weight:.semibold)).lineLimit(1)
            .padding(.horizontal,15).frame(height:34)
            .foregroundStyle(primary ? Color.black.opacity(0.85) : Color.white)
            .background(primary ? Color.ice : .white.opacity(0.09),in:RoundedRectangle(cornerRadius:9))
            .opacity(!enabled ? 0.4 : c.isPressed ? 0.65 : 1)
    }
}

struct TitleBar: View {
    @ObservedObject var s: Studio
    var body: some View {
        HStack(spacing:12) {
            Image(systemName:"sun.horizon.fill").font(.system(size:24,weight:.medium)).foregroundStyle(Color.ice)
            Text("cqdslight").font(.system(size:18,weight:.bold)).tracking(0.2)
            Divider().frame(height:20).padding(.horizontal,6)
            Text(s.name).lineLimit(1).truncationMode(.middle).foregroundStyle(.white.opacity(0.85))
            if s.sample {
                Text("示例").font(.system(size:11)).foregroundStyle(Color.dim)
                    .padding(.horizontal,7).padding(.vertical,3).background(.white.opacity(0.08),in:Capsule())
            }
            Spacer(minLength:2)
            Button { s.help = true } label: { Image(systemName:"questionmark.circle").font(.system(size:17)).foregroundStyle(Color.dim) }
                .buttonStyle(.plain).help("了解手机亮度校准")
            Button { s.choose() } label: { Label("导入照片",systemImage:"plus") }.buttonStyle(ActionStyle())
            if s.files.count > 1 {
                Button("导出当前") { s.export() }.buttonStyle(ActionStyle())
            }
            Button { s.export(all:s.files.count > 1) } label: {
                Label(s.files.count > 1 ? "导出全部 (\(s.files.count))" : "导出照片",systemImage:"square.and.arrow.up")
            }.buttonStyle(ActionStyle(primary:true)).disabled(s.after == nil && s.files.count == 1)
        }.padding(.leading,94).padding(.trailing,20).frame(height:64).background(Color.panel)
    }
}

struct ComparePhoto: View {
    let left: CGImage, right: CGImage
    let mode: PreviewMode
    @State var fraction: CGFloat = 0.5
    func photo(_ cg:CGImage) -> some View {
        Image(decorative:cg,scale:1).resizable().interpolation(.high)
    }
    func tag(_ text:String) -> some View {
        Text(text).font(.system(size:12,weight:.medium))
            .padding(.horizontal,11).padding(.vertical,6)
            .background(.black.opacity(0.54),in:RoundedRectangle(cornerRadius:7))
    }
    var body: some View {
        GeometryReader { geo in
            let size = geo.size
            let x = fraction*size.width
            ZStack(alignment:.topLeading) {
                photo(mode == .original ? left : right)
                if mode == .split {
                    photo(left).mask(alignment:.leading) { Rectangle().frame(width:x) }
                    HStack {
                        tag("原图").opacity(x > 85 ? 1 : 0)
                        Spacer()
                        tag("处理后").opacity(size.width-x > 90 ? 1 : 0)
                    }.padding(14)
                    ZStack {
                        Rectangle().fill(.white.opacity(0.96)).frame(width:1.5)
                        Circle().fill(.white).frame(width:34,height:34)
                            .overlay(Image(systemName:"chevron.left.chevron.right").font(.system(size:13,weight:.bold)).foregroundStyle(.black.opacity(0.8)))
                    }.shadow(color:.black.opacity(0.4),radius:4).position(x:x,y:size.height/2)
                }
            }.contentShape(Rectangle())
             .gesture(DragGesture(minimumDistance:0).onChanged { v in
                 if mode == .split { fraction = min(0.975,max(0.025,v.location.x/size.width)) }
             })
             .onHover { inside in
                 if inside && mode == .split { NSCursor.resizeLeftRight.set() } else { NSCursor.arrow.set() }
             }
             .accessibilityLabel("左右拖动，查看提亮前后")
        }.aspectRatio(CGFloat(left.width)/CGFloat(left.height),contentMode:.fit)
    }
}

struct PreviewArea: View {
    @ObservedObject var s:Studio
    var body: some View {
        VStack(spacing:0) {
            ZStack {
                Color(white:0.07)
                if let a = s.before, let b = s.after {
                    ComparePhoto(left:a,right:b.image,mode:s.mode).id(s.current)
                        .shadow(color:.black.opacity(0.32),radius:12,y:4).padding(26)
                } else if s.loading {
                    ProgressView().controlSize(.small)
                } else {
                    Button("选择照片或拖到这里") { s.choose() }.buttonStyle(ActionStyle())
                }
                if !s.notice.isEmpty {
                    VStack {
                        Spacer()
                        HStack(spacing:10) {
                            Image(systemName:"checkmark.circle.fill").foregroundStyle(Color.ice)
                            Text(s.notice)
                            if !s.exported.isEmpty {
                                Button("在访达中显示") { NSWorkspace.shared.activateFileViewerSelecting(Array(s.exported.prefix(1))) }
                                    .buttonStyle(.plain).foregroundStyle(Color.ice)
                            }
                            Button { s.notice = "" } label:{ Image(systemName:"xmark") }.buttonStyle(.plain)
                        }.padding(13).background(.black.opacity(0.89),in:RoundedRectangle(cornerRadius:12)).padding(.bottom,16)
                    }
                }
            }
            Rectangle().fill(Color.line).frame(height:1)
            HStack(spacing:8) {
                HStack(spacing:6) {
                    Image(systemName:"rectangle.dashed")
                    Text(s.info?.dimensions ?? "—").monospacedDigit()
                }.frame(maxWidth:.infinity,alignment:.leading)
                HStack(spacing:2) {
                    ForEach(PreviewMode.allCases,id:\.self) { m in
                        Button { s.mode = m } label: {
                            HStack(spacing:6) { Image(systemName:m.icon); Text(m.name) }
                            .font(.system(size:12,weight:.medium))
                            .frame(width:75,height:28).contentShape(Rectangle())
                            .background(s.mode == m ? Color.white.opacity(0.13) : .clear,in:RoundedRectangle(cornerRadius:6))
                            .foregroundStyle(s.mode == m ? .white : Color.dim)
                        }.buttonStyle(.plain)
                    }
                }.padding(3).background(Color.well,in:RoundedRectangle(cornerRadius:8))
                Group {
                    if s.files.count > 1 {
                        HStack(spacing:12) {
                            Button {s.select(s.index-1)} label:{ Image(systemName:"chevron.left") }.disabled(s.index==0)
                            Text("\(s.index+1) / \(s.files.count)").monospacedDigit()
                            Button {s.select(s.index+1)} label:{ Image(systemName:"chevron.right") }.disabled(s.index+1==s.files.count)
                        }.buttonStyle(.plain)
                    } else {
                        Label("拖入照片",systemImage:"photo.on.rectangle.angled")
                    }
                }.frame(maxWidth:.infinity,alignment:.trailing)
            }.font(.system(size:12)).foregroundStyle(Color.dim).lineLimit(1)
            .padding(.horizontal,20).frame(height:57).background(Color.panel)
            if s.files.count > 1 {
                ScrollViewReader { proxy in
                    ScrollView(.horizontal,showsIndicators:false) {
                        HStack(spacing:7) {
                            ForEach(Array(s.files.enumerated()),id:\.offset) { i,url in
                                Button { s.select(i) } label: {
                                    Text("\(i+1)   "+url.lastPathComponent).lineLimit(1).truncationMode(.middle)
                                        .frame(maxWidth:165).padding(.horizontal,12).padding(.vertical,8)
                                        .foregroundStyle(i==s.index ? Color.ice : Color.dim)
                                        .background(i==s.index ? Color.ice.opacity(0.11) : Color.line,in:RoundedRectangle(cornerRadius:6))
                                }.buttonStyle(.plain).id(i)
                            }
                        }.padding(.horizontal,14).padding(.vertical,10)
                    }.onChange(of:s.index) { _,i in proxy.scrollTo(i,anchor:.center) }
                }.background(Color.well)
            }
        }
    }
}

struct Histogram: View {
    var bins: [[Double]]
    var body: some View {
        Canvas { ctx, size in
            let w = size.width, h = size.height
            for i in 1...3 {
                var path = Path()
                path.move(to:CGPoint(x:w*CGFloat(i)/4,y:0))
                path.addLine(to:CGPoint(x:w*CGFloat(i)/4,y:h))
                ctx.stroke(path,with:.color(.white.opacity(0.12)),style:StrokeStyle(lineWidth:0.7,dash:[3,4]))
            }
            ctx.blendMode = .screen
            for (i,series) in bins.enumerated() {
                var path = Path()
                path.move(to:CGPoint(x:0,y:h))
                for (j,y) in series.enumerated() {
                    path.addLine(to:CGPoint(x:CGFloat(j)/CGFloat(series.count-1)*w,y:h-y*(h-4)))
                }
                path.addLine(to:CGPoint(x:w,y:h))
                let tint = [Color(red:1,green:0.25,blue:0.32),Color(red:0.18,green:0.89,blue:0.56),Color(red:0.25,green:0.52,blue:1)][i]
                ctx.fill(path,with:.color(tint.opacity(0.52)))
                ctx.stroke(path,with:.color(tint.opacity(0.85)),lineWidth:0.9)
            }
        }.background(Color.well).clipShape(RoundedRectangle(cornerRadius:7))
    }
}

struct LightSlider: View {
    let name:String, icon:String, label:String, bounds:ClosedRange<Double>, step:Double
    @Binding var value:Double
    var body: some View {
        VStack(spacing:6) {
            HStack(spacing:8) {
                Image(systemName:icon).frame(width:16).foregroundStyle(Color.dim)
                Text(name)
                Spacer()
                Text(label).monospacedDigit().foregroundStyle(Color.ice)
            }.font(.system(size:13,weight:.medium))
            Slider(value:$value,in:bounds,step:step)
                .tint(Color.ice).controlSize(.small).labelsHidden().accessibilityLabel(name)
        }
    }
}

struct Inspector: View {
    @ObservedObject var s:Studio
    var body: some View {
        VStack(spacing:0) {
            ScrollView {
                VStack(alignment:.leading,spacing:17) {
                    HStack {
                        Text("输出直方图").font(.system(size:13,weight:.semibold))
                        Spacer()
                        Text("RGB").font(.system(size:11,weight:.medium)).foregroundStyle(Color.dim)
                    }
                    Histogram(bins:s.after?.histogram ?? []).frame(height:83)
                    HStack(spacing:9) {
                        Text("源文件").foregroundStyle(Color.dim)
                        Spacer(minLength:2)
                        if let info = s.info {
                            Text(info.profile.hasPrefix("sRGB") ? "sRGB" : info.profile).lineLimit(1).help(info.profile)
                            Text("·").foregroundStyle(Color.dim)
                            Text(info.range)
                        }
                    }.font(.system(size:12))
                    Divider()
                    HStack {
                        Text("亮度补偿").font(.system(size:15,weight:.semibold))
                        Spacer()
                        Button { s.preset = Adjustment.presets[2] } label: {
                            Label("重置",systemImage:"arrow.counterclockwise").font(.system(size:12)).foregroundStyle(Color.dim)
                        }.buttonStyle(.plain).help("恢复标准档")
                    }
                    HStack(spacing:5) {
                        ForEach(0..<4) { i in
                            let selected = s.preset.index == i
                            Button { s.preset = Adjustment.presets[i] } label: {
                                VStack(spacing:4) {
                                    Text(Adjustment.letters[i]).font(.system(size:14,weight:.semibold))
                                    Text(Adjustment.names[i]).font(.system(size:11,weight:.medium))
                                }.frame(maxWidth:.infinity).frame(height:51)
                                    .foregroundStyle(selected ? Color.ice : .white.opacity(0.78))
                                    .background(selected ? Color.ice.opacity(0.11) : .white.opacity(0.055),in:RoundedRectangle(cornerRadius:8))
                                    .overlay(RoundedRectangle(cornerRadius:8).strokeBorder(selected ? Color.ice.opacity(0.75) : .clear))
                            }.buttonStyle(.plain).help(Adjustment.presets[i].evText)
                        }
                    }
                    LightSlider(name:"曝光补偿",icon:"sun.max",label:s.preset.evText,bounds:-0.5...1.5,step:0.05,value:Binding(get:{s.preset.ev},set:{s.preset.ev = ($0*100).rounded()/100}))
                    LightSlider(name:"暗部提亮",icon:"circle.lefthalf.filled",label:"+\(s.preset.shadows)",bounds:0...40,step:1,value:Binding(get:{Double(s.preset.shadows)},set:{s.preset.shadows = Int($0.rounded())}))
                    HStack {
                        if let a = s.saved, a != s.preset {
                            Button("套用默认") { s.preset = a }.foregroundStyle(Color.dim).buttonStyle(.plain)
                        }
                        Spacer()
                        Button { s.remember() } label: {
                            Label(s.preset == s.saved ? "已设为默认" : "设为我的默认值",systemImage:s.preset == s.saved ? "checkmark" : "bookmark")
                        }.buttonStyle(.plain).foregroundStyle(Color.ice)
                    }.font(.system(size:12))
                    Divider()
                    HStack {
                        Text("导出设置").font(.system(size:15,weight:.semibold))
                        Spacer()
                        Picker("格式",selection:$s.format) {
                            ForEach(Output.allCases,id:\.self) { f in Text(f.rawValue).tag(f) }
                        }.labelsHidden().pickerStyle(.segmented).frame(width:127)
                    }
                    HStack(spacing:6) {
                        Image(systemName:"checkmark.circle.fill").foregroundStyle(Color.ice)
                        Text("sRGB  ·  SDR  ·  原尺寸  ·  " + (s.format == .jpeg ? "质量 96%" : "保留透明"))
                    }.font(.system(size:12)).foregroundStyle(Color.dim)
                }.padding(21)
            }
            Button { s.export(sheet:true) } label: {
                HStack(spacing:11) {
                    Image(systemName:"iphone.gen3").font(.system(size:26,weight:.medium)).foregroundStyle(Color.ice)
                    VStack(alignment:.leading,spacing:5) {
                        Text("生成手机对照图").font(.system(size:13,weight:.semibold))
                        Text("在手机上比较 A–D 四档亮度").font(.system(size:11)).foregroundStyle(Color.dim)
                    }
                    Spacer()
                    Image(systemName:"arrow.up.right").foregroundStyle(Color.ice)
                }.padding(14).background(Color.ice.opacity(0.065),in:RoundedRectangle(cornerRadius:10))
                    .overlay(RoundedRectangle(cornerRadius:10).strokeBorder(Color.ice.opacity(0.16)))
            }.buttonStyle(.plain).padding(19).disabled(s.after == nil)
        }.frame(width:305).background(Color.panel)
    }
}
