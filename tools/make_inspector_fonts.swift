#!/usr/bin/env swift

import CoreGraphics
import CoreText
import Foundation

let root = URL(fileURLWithPath: #filePath).deletingLastPathComponent().deletingLastPathComponent()
let output = root.appendingPathComponent("src/inspector_fonts.cpp")
let first: UInt8 = 0x20
let last: UInt8 = 0x7E
let fonts = [
    ("Barlow15", "BarlowSemiCondensed-SemiBold.ttf", "SemiBold", 15.0),
    ("Barlow18", "BarlowSemiCondensed-SemiBold.ttf", "SemiBold", 18.0),
    ("BarlowMedium18", "BarlowSemiCondensed-Medium.ttf", "Medium", 18.0),
]
let kerningCandidates = "AV AW AY AT FA LT LV LY PA TA TO TR TT TV TW TY VA VO WA WO YA YO Av Aw Ay Ta Te To Tr Tu Ty Va Vo Wa Wo Ya Yo ff fi fl rt rv ry tt ty va vo wa wo ya yo A. A, F. F, L. L, P. P, T. T, V. V, W. W, Y. Y, .A ,A .V ,V .W ,W .Y ,Y".split(separator: " ").map(String.init)

struct GlyphRecord {
    let offset: Int
    let width: Int
    let height: Int
    let advance: Int
    let xOffset: Int
    let yOffset: Int
    let character: Character
}

struct KernRecord: Comparable {
    let left: UInt8
    let right: UInt8
    let adjustment: Int
    static func < (lhs: KernRecord, rhs: KernRecord) -> Bool {
        (Int(lhs.left) << 8 | Int(lhs.right)) < (Int(rhs.left) << 8 | Int(rhs.right))
    }
}

func glyphFor(_ code: UInt8, font: CTFont) -> CGGlyph {
    var character = UniChar(code)
    var glyph: CGGlyph = 0
    guard CTFontGetGlyphsForCharacters(font, &character, &glyph, 1) else { return 0 }
    return glyph
}

func widthOf(_ text: String, font: CTFont) -> Int {
    let attributes = [NSAttributedString.Key(kCTFontAttributeName as String): font]
    let line = CTLineCreateWithAttributedString(NSAttributedString(string: text, attributes: attributes))
    return Int(CTLineGetTypographicBounds(line, nil, nil, nil).rounded())
}

func generate(name: String, sourceName: String, weight: String, size: Double) -> (String, Int, Int, Int, Int) {
    let source = root.appendingPathComponent("third_party/barlow/\(sourceName)")
    guard let provider = CGDataProvider(url: source as CFURL), let graphicsFont = CGFont(provider) else {
        fatalError("Cannot load \(source.path)")
    }
    let font = CTFontCreateWithGraphicsFont(graphicsFont, size, nil, nil)
    let ascent = Int(ceil(CTFontGetAscent(font)))
    let lineHeight = Int(ceil(CTFontGetAscent(font) + CTFontGetDescent(font) + CTFontGetLeading(font)))
    var bitmap = [UInt8]()
    var glyphs = [GlyphRecord]()
    var advances = [UInt8: Int]()

    for code in first...last {
        var glyph = glyphFor(code, font: font)
        var advanceSize = CGSize.zero
        CTFontGetAdvancesForGlyphs(font, .horizontal, &glyph, &advanceSize, 1)
        let advance = Int(advanceSize.width.rounded())
        advances[code] = advance
        let bounds = CTFontGetBoundingRectsForGlyphs(font, .default, &glyph, nil, 1)
        let x0 = Int(floor(bounds.minX))
        let x1 = Int(ceil(bounds.maxX))
        let y0 = Int(floor(bounds.minY))
        let y1 = Int(ceil(bounds.maxY))
        let width = max(0, x1 - x0)
        let height = max(0, y1 - y0)
        let offset = bitmap.count

        if width > 0 && height > 0 {
            var pixels = [UInt8](repeating: 0, count: width * height)
            pixels.withUnsafeMutableBytes { bytes in
                guard let context = CGContext(data: bytes.baseAddress, width: width, height: height,
                                              bitsPerComponent: 8, bytesPerRow: width,
                                              space: CGColorSpaceCreateDeviceGray(),
                                              bitmapInfo: CGImageAlphaInfo.none.rawValue) else { return }
                context.setShouldAntialias(true)
                context.setAllowsAntialiasing(true)
                context.setFillColor(gray: 1, alpha: 1)
                context.translateBy(x: 0, y: CGFloat(height))
                context.scaleBy(x: 1, y: -1)
                // After the top-down context transform, place the baseline so
                // the glyph's bounding-box top is at row zero. Using y1 here
                // maps the baseline to the top edge and clips the ascent.
                var position = CGPoint(x: -x0, y: -y0)
                CTFontDrawGlyphs(font, &glyph, &position, 1, context)
            }
            // CGBitmapContext exposes these grayscale scanlines bottom-up for
            // this CoreText drawing setup. The firmware renderer treats packed
            // row zero as the glyph's visual top, so normalize to top-down here.
            var topDown = [UInt8]()
            topDown.reserveCapacity(pixels.count)
            for row in stride(from: height - 1, through: 0, by: -1) {
                topDown.append(contentsOf: pixels[(row * width)..<((row + 1) * width)])
            }
            for index in stride(from: 0, to: topDown.count, by: 2) {
                let high = UInt8((Int(topDown[index]) * 15 + 127) / 255)
                let low = index + 1 < topDown.count ? UInt8((Int(topDown[index + 1]) * 15 + 127) / 255) : 0
                bitmap.append(high << 4 | low)
            }
        }
        glyphs.append(GlyphRecord(offset: offset, width: width, height: height, advance: advance,
                                  xOffset: x0, yOffset: -y1, character: Character(UnicodeScalar(code))))
    }

    var kern = [KernRecord]()
    for candidate in kerningCandidates {
        let values = Array(candidate.utf8)
        guard values.count == 2, let leftAdvance = advances[values[0]], let rightAdvance = advances[values[1]] else { continue }
        let adjustment = widthOf(candidate, font: font) - leftAdvance - rightAdvance
        if adjustment != 0 { kern.append(KernRecord(left: values[0], right: values[1], adjustment: adjustment)) }
    }
    kern.sort()

    var lines = ["", "// Barlow Semi Condensed \(weight), \(Int(size))px, printable ASCII, 4bpp.",
                 "static const uint8_t \(name)Bitmap[] = {"]
    for index in stride(from: 0, to: bitmap.count, by: 16) {
        let values = bitmap[index..<min(index + 16, bitmap.count)].map { String(format: "0x%02X", $0) }.joined(separator: ", ")
        lines.append("    \(values),")
    }
    lines.append("};")
    lines.append("static const ui_type::Glyph \(name)Glyphs[] = {")
    for item in glyphs {
        lines.append("    {\(item.offset), \(item.width), \(item.height), \(item.advance), \(item.xOffset), \(item.yOffset)},  // \(String(reflecting: String(item.character)))")
    }
    lines.append("};")
    lines.append("static const ui_type::KernPair \(name)Kerning[] = {")
    for item in kern { lines.append("    {\(item.left), \(item.right), \(item.adjustment)},") }
    lines.append("};")
    return (lines.joined(separator: "\n"), kern.count, lineHeight, ascent, bitmap.count)
}

var body = [
    "// Generated by tools/make_inspector_fonts.swift from the independently sourced",
    "// Barlow Semi Condensed SemiBold and Medium fonts. Font Software: SIL OFL 1.1; see",
    "// third_party/barlow/OFL.txt. Do not edit this generated file by hand.",
    "#include \"inspector_fonts.h\"", "", "namespace inspector_fonts {", "namespace {"
]
var records = [(String, Int, Int, Int, Int)]()
for (name, sourceName, weight, size) in fonts {
    let generated = generate(name: name, sourceName: sourceName, weight: weight, size: size)
    body.append(generated.0)
    records.append((name, generated.1, generated.2, generated.3, generated.4))
}
body += ["", "}  // namespace", ""]
for record in records {
    body.append("const ui_type::Font \(record.0) = {\(record.0)Bitmap, \(record.0)Glyphs, \(record.0)Kerning, \(record.1), 0x20, 0x7E, \(record.2), \(record.3)};")
    body.append("// \(record.0): \(record.4) bitmap bytes, \(record.1) kerning pairs.")
}
body += ["", "}  // namespace inspector_fonts", ""]
try body.joined(separator: "\n").write(to: output, atomically: true, encoding: .utf8)
print("wrote \(output.path)")
for record in records { print("\(record.0): \(record.4) bitmap bytes, \(record.1) kerning pairs") }