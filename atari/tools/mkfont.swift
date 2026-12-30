// mkfont.swift FONT.ttf font_art.h [preview.png]: Playfair Display (SIL OFL)
// as 1-bit glyphs for the GEM program, so that it needs no GDOS.
import Foundation
import CoreGraphics
import CoreText
import ImageIO

let args = CommandLine.arguments
let env = ProcessInfo.processInfo.environment
let size = CGFloat(Double(env["SIZE"] ?? "") ?? 15), weight = Double(env["WEIGHT"] ?? "") ?? 500.0
let threshold = UInt8(env["THR"] ?? "") ?? 55
let W = 32, H = 18, base = 13, origin = 4   // cell, baseline row, pen column

let data = CGDataProvider(url: URL(fileURLWithPath: args[1]) as CFURL)!
let cg = CGFont(data)!
let attrs: [CFString: Any] = [
    kCTFontVariationAttribute: [NSNumber(value: 0x77676874): NSNumber(value: weight)],
    kCTFontFeatureSettingsAttribute: [[
        kCTFontOpenTypeFeatureTag: "lnum" as CFString,  // figures on the line
        kCTFontOpenTypeFeatureValue: 1 as CFNumber]],
]
let font = CTFontCreateWithGraphicsFont(cg, size, nil,
    CTFontDescriptorCreateWithAttributes(attrs as CFDictionary))

var glyphs: [(adv: Int, rows: [UInt32], aa: [[UInt32]])] = []
for code in 32...126 {
    let ctx = CGContext(data: nil, width: W, height: H, bitsPerComponent: 8,
        bytesPerRow: W, space: CGColorSpaceCreateDeviceGray(),
        bitmapInfo: CGImageAlphaInfo.none.rawValue)!
    ctx.setShouldSmoothFonts(false)
    let line = CTLineCreateWithAttributedString(NSAttributedString(
        string: String(UnicodeScalar(code)!), attributes: [
            NSAttributedString.Key(kCTFontAttributeName as String): font,
            NSAttributedString.Key(kCTForegroundColorAttributeName as String):
                CGColor(gray: 1, alpha: 1)]))
    let adv = CTLineGetTypographicBounds(line, nil, nil, nil)
    ctx.textPosition = CGPoint(x: origin, y: H - base)
    CTLineDraw(line, ctx)
    let p = ctx.data!.bindMemory(to: UInt8.self, capacity: W * H)
    var rows = [UInt32](repeating: 0, count: H)
    for y in 0..<H {
        for x in 0..<W where p[y * W + x] >= threshold {
            rows[y] |= 0x80000000 >> x
        }
    }
    var aa = [[UInt32]](repeating: [UInt32](repeating: 0, count: H), count: 3)
    for y in 0..<H {
        for x in 0..<W {
            // a little gamma, or the hairlines come out faint
            let level = Int((pow(Double(p[y * W + x]) / 255, 0.8) * 3).rounded())
            if level > 0 { aa[level - 1][y] |= 0x80000000 >> x }
        }
    }
    glyphs.append((Int(adv.rounded()), rows, aa))
}

var out = """
/* made by tools/mkfont.swift from Playfair Display, (C) 2017 The Playfair
   Display Project Authors, SIL Open Font License 1.1 (fonts/OFL.txt) */
#define FONT_W \(W)
#define FONT_H \(H)
#define FONT_ORIGIN \(origin)
static const unsigned char font_adv[95] = {
\(glyphs.map { String($0.adv) }.joined(separator: ","))
};
static const unsigned long font_bits[95][FONT_H] = {

"""
for g in glyphs {
    out += "{" + g.rows.map { String(format: "0x%08xUL", $0) }.joined(separator: ",") + "},\n"
}
out += "};\n/* for anti-aliasing: pixels covered 1/3, 2/3 and wholly */\n"
out += "static const unsigned long font_aa[95][3][FONT_H] = {\n"
for g in glyphs {
    out += "{" + g.aa.map { l in "{" + l.map { String(format: "0x%08xUL", $0) }.joined(separator: ",") + "}" }.joined(separator: ",") + "},\n"
}
out += "};\n"
try! out.write(toFile: args[2], atomically: true, encoding: .utf8)

if args.count > 3 {
    let lines = ["You  North   -280    Tiles left 37", "Across South 136  2 flowers/season",
        "Your turn: click a tile twice to discard.", "Right: Mah-Jong!  (open pung of minors)",
        "Pass  Chow 123  Pung  Kong  Mah-Jong  Continue", "ABCDEFGHIJKLMNOPQRSTUVWXYZ",
        "abcdefghijklmnopqrstuvwxyz 0123456789"]
    let pw = 360, ph = lines.count * 20, z = 4
    let ctx = CGContext(data: nil, width: pw * z, height: ph * z, bitsPerComponent: 8,
        bytesPerRow: pw * z, space: CGColorSpaceCreateDeviceGray(),
        bitmapInfo: CGImageAlphaInfo.none.rawValue)!
    ctx.setFillColor(gray: 1, alpha: 1); ctx.fill(CGRect(x: 0, y: 0, width: pw * z, height: ph * z))
    ctx.setFillColor(gray: 0, alpha: 1)
    for (n, s) in lines.enumerated() {
        var x = 6
        for c in s.unicodeScalars {
            let g = glyphs[Int(c.value) - 32]
            for y in 0..<H {
                for i in 0..<W where g.rows[y] & (0x80000000 >> i) != 0 {
                    ctx.fill(CGRect(x: (x - origin + i) * z, y: (ph - 1 - (n * 20 + 1 + y)) * z, width: z, height: z))
                }
            }
            x += g.adv
        }
    }
    let dst = CGImageDestinationCreateWithURL(URL(fileURLWithPath: args[3]) as CFURL, "public.png" as CFString, 1, nil)!
    CGImageDestinationAddImage(dst, ctx.makeImage()!, nil)
    CGImageDestinationFinalize(dst)
}
