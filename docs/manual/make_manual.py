#!/usr/bin/env python3
"""
Builds docs/BlackLightChorus-User-Manual.pdf.

Reads the version (CMakeLists.txt), control defaults and ranges (Source/Parameters.h) and the
factory presets (Source/Presets.h) from the source, so the manual stays in step with the plugin.
Screenshots come from docs/images/ (rendered from the real editor by tests/PluginTests.cpp).

Requires: pip install reportlab pillow
Run from anywhere: python3 docs/manual/make_manual.py
"""
import os, re
from PIL import Image as PILImage
from reportlab.lib.pagesizes import letter
from reportlab.lib.units import inch
from reportlab.lib import colors
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib.enums import TA_CENTER
from reportlab.lib.utils import ImageReader
from reportlab.platypus import (BaseDocTemplate, PageTemplate, Frame, Paragraph, Spacer, Table, TableStyle,
                                Image, PageBreak, KeepTogether, NextPageTemplate, CondPageBreak)
from reportlab.pdfbase import pdfmetrics
from reportlab.pdfbase.ttfonts import TTFont

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))
OUT  = os.path.join(ROOT, "docs", "BlackLightChorus-User-Manual.pdf")
IMG  = os.path.join(ROOT, "docs", "images")
SRC  = os.path.join(ROOT, "Source")
CROPS = os.path.join(HERE, "build")
VERSION = re.search(r"project\(BlackLightChorus VERSION ([0-9.]+)", open(os.path.join(ROOT, "CMakeLists.txt")).read()).group(1)

FONTS = os.path.join(ROOT, "Resources", "Fonts")
pdfmetrics.registerFont(TTFont("Display", os.path.join(FONTS, "ArchivoBlack-Regular.ttf")))
pdfmetrics.registerFont(TTFont("Mono",    os.path.join(FONTS, "ShareTechMono-Regular.ttf")))

# colours (from Source/ui/Theme.h)
WALL   = colors.HexColor("#07040C")
VIOLET = colors.HexColor("#8F3DFF")
DEEP   = colors.HexColor("#4A12B8")
LAV    = colors.HexColor("#C77DFF")
CORE   = colors.HexColor("#F1E0FF")
GREEN  = colors.HexColor("#4DFF74")
PINK   = colors.HexColor("#FF3FC8")
ORANGE = colors.HexColor("#FF8A1E")
YELLOW = colors.HexColor("#ECFF3A")
CYAN   = colors.HexColor("#3FF5FF")
INK    = colors.HexColor("#17131F")
SOFT   = colors.HexColor("#F4F0FA")
RULE   = colors.HexColor("#DDD6E8")
MUTED  = colors.HexColor("#6E6880")
PURPLE_TEXT = colors.HexColor("#5A1FC7")
GREEN_TEXT  = colors.HexColor("#0F8A3A")

S = {
    "h1":   ParagraphStyle("h1", fontName="Display", fontSize=20, leading=25, textColor=INK, spaceAfter=10),
    "h2":   ParagraphStyle("h2", fontName="Display", fontSize=12.5, leading=17, textColor=PURPLE_TEXT, spaceBefore=12, spaceAfter=5),
    "h3":   ParagraphStyle("h3", fontName="Helvetica-Bold", fontSize=10.5, leading=14, textColor=INK, spaceBefore=8, spaceAfter=3),
    "body": ParagraphStyle("body", fontName="Helvetica", fontSize=9.6, leading=13.6, textColor=INK, spaceAfter=6),
    "bul":  ParagraphStyle("bul", fontName="Helvetica", fontSize=9.6, leading=13.4, textColor=INK, leftIndent=14, bulletIndent=3, spaceAfter=2.5),
    "cell": ParagraphStyle("cell", fontName="Helvetica", fontSize=8.6, leading=11.2, textColor=INK),
    "head": ParagraphStyle("head", fontName="Mono", fontSize=9, leading=11, textColor=colors.white),
    "cap":  ParagraphStyle("cap", fontName="Helvetica-Oblique", fontSize=8.4, leading=11, textColor=MUTED, alignment=TA_CENTER, spaceBefore=3, spaceAfter=10),
    "note": ParagraphStyle("note", fontName="Helvetica", fontSize=9, leading=12.6, textColor=INK),
    "toc":  ParagraphStyle("toc", fontName="Helvetica", fontSize=10.5, leading=18.5, textColor=INK),
    "code": ParagraphStyle("code", fontName="Mono", fontSize=9.4, leading=13, textColor=GREEN),
}

def P(t, s="body"): return Paragraph(t, S[s])
def bullets(items): return [Paragraph(i, S["bul"], bulletText="\u2022") for i in items]
def mono(t): return f"<font face='Mono'>{t}</font>"

def note(text, colour=VIOLET):
    t = Table([[Paragraph(text, S["note"])]], colWidths=[6.5 * inch])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), SOFT), ("LINEBEFORE", (0, 0), (0, -1), 3, colour),
                           ("LEFTPADDING", (0, 0), (-1, -1), 10), ("RIGHTPADDING", (0, 0), (-1, -1), 10),
                           ("TOPPADDING", (0, 0), (-1, -1), 7), ("BOTTOMPADDING", (0, 0), (-1, -1), 7)]))
    return t

def code(lines):
    t = Table([[Paragraph("<br/>".join(lines), S["code"])]], colWidths=[6.5 * inch])
    t.setStyle(TableStyle([("BACKGROUND", (0, 0), (-1, -1), WALL), ("LEFTPADDING", (0, 0), (-1, -1), 10),
                           ("TOPPADDING", (0, 0), (-1, -1), 7), ("BOTTOMPADDING", (0, 0), (-1, -1), 7)]))
    return t

def table(rows, widths, accent=DEEP):
    data = []
    for r, row in enumerate(rows):
        style = "head" if r == 0 else "cell"
        data.append([Paragraph(c, S[style]) if isinstance(c, str) else c for c in row])
    t = Table(data, colWidths=widths, repeatRows=1)
    st = [("VALIGN", (0, 0), (-1, -1), "TOP"), ("LINEBELOW", (0, 0), (-1, -1), 0.4, RULE),
          ("TOPPADDING", (0, 0), (-1, -1), 4), ("BOTTOMPADDING", (0, 0), (-1, -1), 4),
          ("LEFTPADDING", (0, 0), (-1, -1), 5), ("RIGHTPADDING", (0, 0), (-1, -1), 5),
          ("BACKGROUND", (0, 0), (-1, 0), accent)]
    for r in range(2, len(rows), 2):
        st.append(("BACKGROUND", (0, r), (-1, r), SOFT))
    t.setStyle(TableStyle(st))
    return t

def shot(path, width=6.5 * inch, caption=None):
    iw, ih = ImageReader(path).getSize()
    out = [Image(path, width=width, height=width * ih / iw)]
    if caption: out.append(P(caption, "cap"))
    return KeepTogether(out)

# ---------------------------------------------------------------- crops of the 2x screenshot
os.makedirs(CROPS, exist_ok=True)
full2x = PILImage.open(os.path.join(IMG, "editor@2x.png")).convert("RGB")
def crop(name, x, y, w, h):   # canvas coordinates (1000 x 660)
    p = os.path.join(CROPS, name + ".png")
    full2x.crop((x * 2, y * 2, (x + w) * 2, (y + h) * 2)).save(p)
    return p
C_TOP       = crop("top", 0, 0, 1000, 168)
C_TAPEPATH  = crop("tapepath", 16, 168, 968, 104)
C_TRANSPORT = crop("transport", 16, 270, 596, 204)
C_HEADS     = crop("heads", 612, 270, 372, 204)
C_TAPE      = crop("tape", 16, 474, 496, 182)
C_OUTPUT    = crop("output", 512, 474, 472, 182)
C_KNOB      = crop("knob", 535, 496, 132, 140)

# ---------------------------------------------------------------- data from source
params_src = open(os.path.join(SRC, "Parameters.h")).read()
DEF = {}
for pid, name, d in re.findall(r'percent \(ids::(\w+), "([^"]+)", ([0-9.]+)f\)', params_src):
    DEF[pid] = f"{float(d):g} %"
for pid, name, lo, hi, c, d in re.findall(r'hz \(ids::(\w+), "([^"]+)", ([0-9.]+)f, ([0-9.]+)f, ([0-9.]+)f, ([0-9.]+)f\)', params_src):
    DEF[pid] = f"{float(d):g} Hz ({float(lo):g}-{float(hi):g})"
DEF["heads"]   = re.search(r'"Heads", 1, 4, (\d)\)', params_src).group(1)
DEF["spacing"] = re.search(r'skewed \(0\.5f, 20\.0f, 5\.0f\), ([0-9.]+)f', params_src).group(1).rstrip("0").rstrip(".") + " ms (0.5-20)"
DEF["output"]  = "0 dB (-18 to +6)"

presets_src = open(os.path.join(SRC, "Presets.h")).read()
PRESETS = re.findall(r'\{\s*"([A-Z0-9 ]+)",\s*"([^"]+)"', presets_src)

ID_NAME = {"wow": "WOW", "wow_rate": "WOW RATE", "flutter": "FLUTTER", "flutter_rate": "FLUTTER RATE", "drift": "DRIFT",
           "splice": "SPLICE", "heads": "HEADS", "spacing": "SPACING", "wear": "HEAD WEAR", "saturation": "SATURATION",
           "crosstalk": "CROSSTALK", "stereo": "STEREO", "mix": "MIX", "output": "OUTPUT"}
def d(pid): return DEF[pid]

# ---------------------------------------------------------------- page decoration
def cover(c, doc):
    w, h = letter
    c.saveState()
    c.setFillColor(WALL); c.rect(0, 0, w, h, fill=1, stroke=0)
    # violet bloom: stacked translucent ellipses
    cx, cy = w / 2, h - 2.1 * inch
    for i in range(26, 0, -1):
        a = 0.022 if i > 8 else 0.05
        c.setFillColor(VIOLET, alpha=a)
        c.ellipse(cx - i * 0.2 * inch, cy - i * 0.06 * inch, cx + i * 0.2 * inch, cy + i * 0.06 * inch, fill=1, stroke=0)
    # the fixture
    c.setFillColor(colors.HexColor("#3E3C46")); c.roundRect(0.9 * inch, cy - 0.2 * inch, w - 1.8 * inch, 0.42 * inch, 4, fill=1, stroke=0)
    for i, col in enumerate([colors.HexColor("#A24BFF"), colors.HexColor("#D38CFF"), CORE]):
        inset = i * 0.045 * inch
        c.setFillColor(col)
        c.roundRect(1.05 * inch, cy - 0.1 * inch + inset, w - 2.1 * inch, 0.2 * inch - 2 * inset, (0.1 * inch - inset), fill=1, stroke=0)
    # title in UV paint
    c.setFont("Display", 40)
    for r, a in ((3, 0.06), (1.5, 0.12)):
        c.setFillColor(GREEN, alpha=a)
        for k in range(8):
            import math
            c.drawCentredString(w / 2 + r * math.cos(k * math.pi / 4), h - 3.55 * inch + r * math.sin(k * math.pi / 4), "BLACK LIGHT")
    c.setFillColor(colors.HexColor("#C4FFCF"), alpha=1); c.drawCentredString(w / 2, h - 3.55 * inch, "BLACK LIGHT")
    c.setFillColor(PINK); c.drawCentredString(w / 2, h - 4.15 * inch, "CHORUS")
    c.setFont("Mono", 14); c.setFillColor(CYAN)
    c.drawCentredString(w / 2, h - 4.6 * inch, "TAPE TRANSPORT CHORUS  \u00b7  VST3 + STANDALONE")
    c.setFont("Mono", 12); c.setFillColor(LAV)
    c.drawCentredString(w / 2, h - 4.95 * inch, f"USER MANUAL  \u00b7  VERSION {VERSION}")
    # screenshot
    iw, ih = ImageReader(os.path.join(IMG, "editor.png")).getSize()
    sw = 6.2 * inch; sh = sw * ih / iw
    c.drawImage(os.path.join(IMG, "editor.png"), (w - sw) / 2, 0.75 * inch, sw, sh)
    c.setStrokeColor(VIOLET); c.setLineWidth(0.8); c.rect((w - sw) / 2, 0.75 * inch, sw, sh, fill=0, stroke=1)
    c.setFont("Mono", 9); c.setFillColor(MUTED)
    c.drawCentredString(w / 2, 0.42 * inch, "github.com/LexLongcoding/BlackLightChorus")
    c.restoreState()

def page(c, doc):
    w, h = letter
    c.saveState()
    c.setFillColor(WALL); c.rect(0, h - 0.55 * inch, w, 0.55 * inch, fill=1, stroke=0)
    c.setFillColor(VIOLET, alpha=0.9); c.roundRect(0.75 * inch, h - 0.33 * inch, w - 1.5 * inch, 0.07 * inch, 1.5, fill=1, stroke=0)
    c.setFillColor(CORE); c.roundRect(0.78 * inch, h - 0.31 * inch, w - 1.56 * inch, 0.03 * inch, 1, fill=1, stroke=0)
    c.setFont("Display", 9); c.setFillColor(colors.HexColor("#C4FFCF"))
    c.drawString(0.75 * inch, h - 0.47 * inch, "BLACK LIGHT")
    c.setFillColor(PINK); c.drawString(0.75 * inch + pdfmetrics.stringWidth("BLACK LIGHT ", "Display", 9), h - 0.47 * inch, "CHORUS")
    c.setFont("Mono", 9); c.setFillColor(LAV)
    c.drawRightString(w - 0.75 * inch, h - 0.47 * inch, f"USER MANUAL v{VERSION}")
    c.setFillColor(MUTED); c.drawCentredString(w / 2, 0.45 * inch, str(doc.page))
    c.restoreState()

doc = BaseDocTemplate(OUT, pagesize=letter, leftMargin=inch, rightMargin=inch, topMargin=0.85 * inch, bottomMargin=0.75 * inch,
                      title="Black Light Chorus - User Manual", author="LexLongcoding", subject="Tape chorus VST3")
frame = Frame(doc.leftMargin, doc.bottomMargin, doc.width, doc.height, id="f")
doc.addPageTemplates([PageTemplate("cover", [frame], onPage=cover), PageTemplate("page", [frame], onPage=page)])

W = 6.5 * inch
story = [NextPageTemplate("page"), PageBreak()]

# ---------------------------------------------------------------- contents
story += [P("Contents", "h1")]
for i, t in enumerate(["What it is", "Installing", "Quick start", "The panel", "The black light and UV paint",
                       "Transport: Wow, Flutter, Drift, Splice", "Heads: count, spacing, wear", "Tape: Saturation, Crosstalk, Stereo",
                       "Output: Mix, Output", "Factory presets", "Recipes", "How it works", "Specifications", "Troubleshooting",
                       "License and credits"], 1):
    story.append(P(f"{i:>2}.&nbsp;&nbsp;{t}", "toc"))
story.append(PageBreak())

# ---------------------------------------------------------------- 1
story += [P("1. What it is", "h1"),
    P("<b>Black Light Chorus</b> is a chorus built from a tape machine instead of an LFO. Your audio is recorded onto a "
      "virtual stereo tape and read back by up to <b>four playback heads</b>. All of them sit on <b>one mechanical "
      "transport</b>: a reel that is slightly out of round (wow), a capstan and pinch roller that are not quite true "
      "(flutter), a motor servo that hunts (drift), and an optional tape loop with a bumpy splice."),
    P("Because every voice comes from the same transport, the voices move <i>together but not in step</i>: a speed "
      "wobble reaches the first head, then the next head a moment later, and so on. That is what gives it a mechanical, "
      "slightly unstable sound that is different from the even, glassy sweep of a Juno-style chorus."),
    P("What it is <b>not</b>: a tape-degradation effect. There is no hiss, no dropouts and no head-switching noise, and "
      "silence in stays silence out. The tape only adds pitch movement, timing offsets, saturation and head colour."),
    note("<b>The black light.</b> A UV tube runs across the top of the window. It glows brighter the more effect you "
         "apply, and the knobs and lettering are drawn in UV-reactive paint, so they light up with it. At MIX 0 the "
         "tube is off and the panel goes dark. See section 5."),
]

# ---------------------------------------------------------------- 2
story += [PageBreak(), P("2. Installing", "h1"),
    P("Download the zip for your system from the <b>Releases</b> page of the GitHub repository "
      "(github.com/LexLongcoding/BlackLightChorus/releases), unzip it, and copy <b>Black Light Chorus.vst3</b> to your VST3 folder:"),
    table([["System", "VST3 folder"],
           ["Windows", mono("C:\\Program Files\\Common Files\\VST3\\")],
           ["macOS", mono("~/Library/Audio/Plug-Ins/VST3/")],
           ["Linux", mono("~/.vst3/")]], [1.4 * inch, 5.1 * inch]),
    Spacer(1, 8),
    P("Then rescan plugins in your DAW. It appears as <b>Black Light Chorus</b> by <b>LexLongcoding</b> in the "
      "Modulation category. The zip also has a <b>Standalone</b> app, handy for trying it on a live input."),
    note("<b>macOS:</b> the builds are not notarised. If macOS refuses to load the plugin, open Terminal and run<br/>"
         + mono('xattr -dr com.apple.quarantine ~/Library/Audio/Plug-Ins/VST3/"Black Light Chorus.vst3"') +
         "<br/>then restart your DAW.", PINK),
    Spacer(1, 6),
    P("Channels: stereo in / stereo out, mono in / stereo out (the chorus creates the width), or mono in / mono out."),
]

# ---------------------------------------------------------------- 3
story += [P("3. Quick start", "h1"),
    *bullets([
        "Put Black Light Chorus on a synth pad, a clean guitar, an electric piano or a vocal bus.",
        "The default preset, <b>BLACK LIGHT</b>, is a three-head chorus with gentle wow, a little flutter and drift, at 50% mix.",
        "Turn <b>WOW</b> up for slower, deeper pitch sway, or <b>FLUTTER</b> for a faster, grittier shimmer.",
        "Change <b>HEADS</b> (1-4) and <b>SPACING</b> to go from a tight doubler (2 heads, 2 ms) to a wide smear (4 heads, 15 ms).",
        "Add <b>SATURATION</b> to drive the tape for warmth and gentle compression.",
        "Use <b>STEREO</b> to make the left and right sides wander apart.",
        "Set <b>MIX</b> for how much tape you hear. The black light follows along.",
        "Double-click any knob to reset it. Drag up/down or left/right to turn it.",
    ]),
]
story.append(PageBreak())

# ---------------------------------------------------------------- 4
story += [P("4. The panel", "h1"),
    shot(os.path.join(IMG, "editor.png"), W, "The full window at the default settings."),
    table([["Area", "What it is"],
           ["Black light (top)", "The UV tube. Its brightness shows how much effect is applied. See section 5."],
           ["Title and preset", "Factory presets: the menu, or the &lt; and &gt; buttons to step through them."],
           ["Transport display", "A live side view of the tape path: supply reel, REC head, playback heads PB1-PB4 at their "
                                 "real spacing, capstan and pinch roller, take-up reel. The tape moves and shakes with the "
                                 "same wow and flutter you hear, and SPEED shows the current speed error in percent."],
           ["TRANSPORT", "Wow, Wow Rate, Flutter, Flutter Rate, Drift, Splice: how the tape moves."],
           ["HEADS", "Heads, Spacing, Head Wear: how many voices, how far apart, how different."],
           ["TAPE", "Saturation, Crosstalk, Stereo: what the tape does to the sound."],
           ["OUTPUT", "Mix, Output and the UV readout (the effect amount as a percentage)."]],
          [1.5 * inch, 5.0 * inch]),
    Spacer(1, 6),
    P("The window can be resized from the bottom-right corner (60% to 200%); it keeps its proportions."),
]
story.append(PageBreak())

# ---------------------------------------------------------------- 5
story += [P("5. The black light and UV paint", "h1"),
    shot(C_TOP, W, "The UV fixture: an aluminium channel with two screws, tube sockets at both ends, and the tube."),
    P("The tube's brightness is the <b>effect amount</b>. It is worked out from your settings: MIX sets the overall level, "
      "and WOW, FLUTTER, DRIFT, SPLICE, SATURATION, STEREO, HEAD WEAR, the number of heads and CROSSTALK all add to it. "
      "MIX 0 turns it off completely. While audio plays it also <b>breathes</b> a little: brighter when the tape is "
      "changing the sound more, and with a faint shimmer that follows the live transport."),
    P("Everything printed on the panel is drawn in <b>fluorescent paint</b>: the glow-in-the-dark knob caps, the "
      "lettering, the section outlines and the scale dots. Under a brighter tube they glow more strongly and get a soft "
      "halo; with the tube off they fade to dull grey-green (a little room light keeps them readable)."),
]
row = Table([[Image(os.path.join(IMG, "editor_off.png"), width=2.12 * inch, height=2.12 * inch * 660 / 1000),
              Image(os.path.join(IMG, "editor_dim.png"), width=2.12 * inch, height=2.12 * inch * 660 / 1000),
              Image(os.path.join(IMG, "editor_full.png"), width=2.12 * inch, height=2.12 * inch * 660 / 1000)],
             [P("MIX 0: tube off", "cap"), P("SUBTLE DOUBLER at low mix", "cap"), P("BROKEN TRANSPORT: full UV", "cap")]],
            colWidths=[2.17 * inch] * 3)
row.setStyle(TableStyle([("ALIGN", (0, 0), (-1, -1), "CENTER"), ("LEFTPADDING", (0, 0), (-1, -1), 1), ("RIGHTPADDING", (0, 0), (-1, -1), 1)]))
story += [row,
    P("The <b>UV</b> readout in the OUTPUT section shows the same amount as a number (0-100%) and a strip of segments."),
    KeepTogether([P("The knobs", "h2"),
        Table([[Image(C_KNOB, width=1.3 * inch, height=1.3 * inch * 140 / 132),
                P("Each knob is a glow-in-the-dark cap: a scalloped skirt, a smooth raised top and a dark pointer slot "
                  "that does not glow. Around it, a ring of fluorescent dots lights up to the current value in the "
                  "section's colour (pink for TRANSPORT, orange for HEADS, yellow for TAPE, cyan for OUTPUT). The "
                  "name and the value are printed under the knob.<br/><br/>"
                  "<b>Drag</b> up/down or left/right to turn. <b>Double-click</b> to reset to the default. "
                  "The HEADS knob has four positions.")]],
              colWidths=[1.5 * inch, 5.0 * inch])]),
]
story.append(PageBreak())

# ---------------------------------------------------------------- 6
story += [P("6. Transport", "h1"),
    shot(C_TRANSPORT, W * 0.9, "TRANSPORT: the speed faults of the machine."),
    shot(C_TAPEPATH, W, "The transport display shows the same motion: watch the tape shake and the SPEED readout move."),
    table([["Control", "Default", "What it does"],
           ["WOW", d("wow"), "Slow pitch sway from an eccentric reel. The reel is not perfectly round, so the shape is not a pure sine, "
                             "and the reel's speed slowly changes as tape winds on, so the <b>rate itself wanders</b> by about ±12%. "
                             "Up to 4 ms of tape-position movement."],
           ["WOW RATE", d("wowRate"), "How fast the reel turns. Below 0.4 Hz it is a seasick sway; above 1.5 Hz it turns into vibrato."],
           ["FLUTTER", d("flutter"), "Faster, smaller pitch movement from the capstan and pinch roller. The capstan has a slight bend (so the "
                                     "flutter has 2nd and 3rd harmonics, not a pure sine), and the pinch roller turns at a different, "
                                     "non-integer rate, so the pattern never repeats exactly. FLUTTER also adds <b>scrape flutter</b>: "
                                     "a tiny band of noise around 100 Hz from the tape rubbing on the guides, which roughens the sidebands."],
           ["FLUTTER RATE", d("flutterRate"), "The capstan rotation rate. 5-9 Hz is classic deck flutter; 12-20 Hz becomes a fizzy, grainy shimmer."],
           ["DRIFT", d("drift"), "Slow random speed hunting of the motor servo, plus independent jitter at each head's tape guide. "
                                 "This is what keeps the chorus from ever sounding like a loop."],
           ["SPLICE", d("splice"), "The tape is a loop, and its splice passes the heads about every 2.9 seconds: a short pitch jolt and "
                                   "a brief dip in level as the tape lifts off the heads. 0 turns it off. It hits each head a moment "
                                   "after the one before, so with several heads it flams."]],
          [1.15 * inch, 1.05 * inch, 4.3 * inch], accent=colors.HexColor("#9A1C75")),
    Spacer(1, 6),
    note("Measured on a 1 kHz tone through one head: WOW at its default 35% moves the pitch by about ±6.7 cents, FLUTTER "
         "at 25% by about ±3.8 cents, and WOW, FLUTTER and DRIFT all at 100% by about ±55 cents (see Specifications).", PINK),
]
story.append(PageBreak())

# ---------------------------------------------------------------- 7
story += [P("7. Heads", "h1"),
    shot(C_HEADS, W * 0.6, "HEADS: how many voices, how far apart, how different."),
    table([["Control", "Default", "What it does"],
           ["HEADS", d("heads"), "How many playback heads are reading the tape (1-4). Each head is one chorus voice. Heads fade in and "
                                 "out over about 40 ms, so changing this never clicks, and the wet level is kept steady as heads are "
                                 "added."],
           ["SPACING", d("spacing"), "The gap between neighbouring heads along the tape. The first head reads 3.2 ms behind the record "
                                     "head; each further head is one SPACING later (4 heads at 20 ms reach about 63 ms). Small spacings "
                                     "thicken (doubling, comb colour); large ones become a slap of separate copies. Moving this knob "
                                     "slides the head block, so you hear a short pitch bend, as you would on a real machine. "
                                     "Spacing also sets how much later the transport wobble reaches each head."],
           ["HEAD WEAR", d("wear"), "How worn and mismatched the heads are. Every head has its own fixed character (gap loss, head bump, "
                                    "low cut); HEAD WEAR scales how strong those differences are. At 0 all heads are clean and bright "
                                    "(about 17 kHz); at 100 the duller heads roll off as low as 2.4-8 kHz and the low-end head bumps "
                                    "(76-135 Hz) grow to almost +3 dB."]],
          [1.15 * inch, 1.05 * inch, 4.3 * inch], accent=colors.HexColor("#B3560A")),
    Spacer(1, 8),
    P("The four heads", "h3"),
    table([["Head", "Gap loss", "Head bump", "Low cut", "Stereo position (at STEREO 100)"],
           ["PB1", "brightest", "92 Hz, +2.0 dB", "28 Hz", "centre"],
           ["PB2", "dull", "118 Hz, +1.2 dB", "40 Hz", "left"],
           ["PB3", "medium", "76 Hz, +2.8 dB", "34 Hz", "right"],
           ["PB4", "dullest", "135 Hz, +1.6 dB", "48 Hz", "slightly left"]],
          [0.7 * inch, 1.1 * inch, 1.3 * inch, 0.9 * inch, 2.5 * inch], accent=colors.HexColor("#B3560A")),
]
story.append(PageBreak())

# ---------------------------------------------------------------- 8
story += [P("8. Tape", "h1"),
    shot(C_TAPE, W * 0.75, "TAPE: what the tape itself does to the sound."),
    table([["Control", "Default", "What it does"],
           ["SATURATION", d("saturation"), "How hard the signal hits the tape. It goes through pre-emphasis (so highs saturate first), an "
                                           "asymmetric soft clip (the bias adds even harmonics) and de-emphasis. Quiet signals stay at "
                                           "unity gain; peaks are compressed gently. Loud passages also lose a little top end, like "
                                           "real tape self-erasure. Only the tape (wet) path is saturated, the dry signal stays clean."],
           ["CROSSTALK", d("crosstalk"), "Leakage between the left and right tape tracks, low-passed at about 2.4 kHz, so each side picks up "
                                         "a soft, darker copy of the other. Glues wide settings together."],
           ["STEREO", d("stereo"), "Stereo instability. The tape skews slightly as it runs, so the right track gets the transport wobble "
                                   "later than the left (up to 0.4 s), and the two tracks slide against each other under every "
                                   "head (azimuth error: timing and top-end differences). It also spreads the heads across the stereo "
                                   "field and lets each head's left/right balance wander a little. At 0 the effect is mono-compatible "
                                   "and centred; at 100 it is wide and restless."]],
          [1.15 * inch, 1.05 * inch, 4.3 * inch], accent=colors.HexColor("#7E8A00")),
]

# ---------------------------------------------------------------- 9
story += [P("9. Output", "h1"),
    shot(C_OUTPUT, W * 0.72, "OUTPUT: the dry/wet balance, the output level and the UV readout. "
         "The plugin adds no latency; the wet signal is naturally a few ms behind the dry, as in any chorus."),
    table([["Control", "Default", "What it does"],
           ["MIX", d("mix"), "Dry/wet balance with a constant-power law, so the level stays steady across the range. 50% is the "
                             "classic chorus balance; 100% is the tape alone (pure vibrato-like pitch movement). MIX also sets "
                             "how bright the black light can get."],
           ["OUTPUT", d("output"), "Output level after the mix."]],
          [1.15 * inch, 1.05 * inch, 4.3 * inch], accent=colors.HexColor("#0A8A92")),
]
story.append(CondPageBreak(4 * inch))

# ---------------------------------------------------------------- 10
story += [P("10. Factory presets", "h1"),
    P("Pick presets from the menu at the top right, or step through them with the &lt; and &gt; buttons. Hosts also list "
      "them as programs. Your own settings are saved with your project."),
    table([["Preset", "Character"]] + [[f"<b>{n}</b>", desc] for n, desc in PRESETS], [1.9 * inch, 4.6 * inch]),
]

# ---------------------------------------------------------------- 11
story += [P("11. Recipes", "h1"),
    table([["Goal", "Settings"],
           ["Classic tape chorus on a pad", "BLACK LIGHT, then WOW 40, WOW RATE 0.7 Hz, MIX 50."],
           ["Wide guitar doubler", "HEADS 2, SPACING 2-3 ms, WOW 15, FLUTTER 10, STEREO 70, MIX 40."],
           ["Warped cassette demo", "WOW 70, WOW RATE 0.35 Hz, DRIFT 50, HEAD WEAR 60, SATURATION 50, MIX 70."],
           ["Gritty shimmer on keys", "FLUTTER 60, FLUTTER RATE 14 Hz, WOW 10, HEADS 3, SPACING 4 ms."],
           ["Tape vibrato", "HEADS 1, MIX 100, WOW 50, WOW RATE 2.5 Hz, STEREO 0."],
           ["Rhythmic flam from a tape loop", "SPLICE 70, HEADS 3, SPACING 12 ms. The splice lands on each head in turn."],
           ["Thicken a mix bus without wobble", "SUBTLE DOUBLER, MIX 20-30, SATURATION 30."]],
          [2.2 * inch, 4.3 * inch]),
]
story.append(PageBreak())

# ---------------------------------------------------------------- 12
story += [P("12. How it works", "h1"),
    code(["INPUT",
          " -> RECORD     pre-emphasis -> asymmetric tape saturation -> de-emphasis -> self-erasure LP",
          " -> TAPE       one stereo tape, two tracks",
          " -> TRANSPORT  wow (eccentric reel, wandering rate) + flutter (capstan + pinch roller)",
          "               + scrape + drift (servo) + splice      -> one shared speed history",
          " -> HEADS 1-4  each reads the history with its own lag, plus its own guide jitter and",
          "               azimuth wander; Hermite-interpolated reads; gap loss + head bump + low cut",
          " -> crosstalk between tracks -> constant-power dry/wet -> OUTPUT"]),
    Spacer(1, 8),
    P("<b>One transport, many heads.</b> An LFO chorus gives every voice its own oscillator. Here all voices share one "
      "transport, and the disturbance travels along the tape path: head 1 feels a speed change first, head 2 a little later "
      "and so on (60 ms plus about 28x the head spacing per head). The voices are correlated, like copies from the same "
      "machine, but never exactly in step."),
    P("<b>Mechanical waveforms.</b> Wow is an eccentric reel with a slowly wandering rate; flutter is a bent capstan "
      "(1st, 2nd, 3rd harmonics) plus a pinch roller at 0.413x the capstan rate; scrape flutter is band-limited noise; drift "
      "is smooth random motion. Nothing is a clean sine, so it does not sound like a synth chorus."),
    P("<b>Smooth by design.</b> Parameters are smoothed (about 25 ms), heads fade in and out, the head block glides when "
      "SPACING moves, and the splice jolt has a soft attack, so automation never clicks. The DSP is a single header with "
      "no framework dependency (Source/dsp/TapeChorusEngine.h) and is tested offline by tests/dsp_test.cpp."),
]

# ---------------------------------------------------------------- 13
story += [P("13. Specifications", "h1"),
    table([["", ""],
           ["Formats", "VST3 (Windows, macOS universal, Linux) and Standalone"],
           ["Channels", "stereo/stereo, mono/stereo, mono/mono"],
           ["Sample rates", "tested 22.05-192 kHz"],
           ["Latency", "0 samples"],
           ["Tape length", "250 ms buffer per track; heads reach up to about 75 ms with full modulation"],
           ["Pitch movement (1 kHz tone, one head)", "WOW 35% alone about ±6.7 cents; FLUTTER 25% alone about ±3.8; WOW, FLUTTER and DRIFT at max about ±55"],
           ["Level", "within 0.2 dB of the input at the default settings (music); wet level within 1 dB from 1 to 4 heads"],
           ["Saturation", "-3 dBFS 200 Hz sine: about 3.8 dB of peak compression at 100%; 2nd harmonic about -22 dB"],
           ["Noise", "none added: silence in, silence out"],
           ["CPU", "4 heads, stereo, 48 kHz: about 60x realtime on one core"]],
          [2.3 * inch, 4.2 * inch]),
]

# ---------------------------------------------------------------- 14
story += [CondPageBreak(3 * inch), P("14. Troubleshooting", "h1"),
    table([["Problem", "Fix"],
           ["The plugin does not show up", "Check it is in the right VST3 folder (section 2) and rescan. On macOS, remove the quarantine flag."],
           ["The panel is dark", "MIX is at 0: the black light is off. Turn MIX up."],
           ["Sounds seasick", "Lower WOW or raise WOW RATE above 0.8 Hz; lower DRIFT."],
           ["Too wide / phasey in mono", "Lower STEREO and CROSSTALK; at STEREO 0 the effect is centred."],
           ["A regular thump every few seconds", "That is SPLICE. Set it to 0."],
           ["Pitch bends when I move SPACING", "That is the head block sliding. Automate SPACING slowly, or set it before playing."],
           ["Too dull", "Lower HEAD WEAR and SATURATION."]],
          [2.2 * inch, 4.3 * inch]),
]

# ---------------------------------------------------------------- 15
story += [P("15. License and credits", "h1"),
    P("Black Light Chorus is free software under the <b>GNU Affero General Public License v3.0 or later</b> (see LICENSE). "
      "It is built with <b>JUCE</b> (used under the AGPLv3) and the <b>VST 3 SDK</b>. Fonts: <b>Archivo Black</b> and "
      "<b>Share Tech Mono</b>, both under the SIL Open Font License 1.1. VST is a registered trademark of Steinberg Media "
      "Technologies GmbH."),
    P(f"Source code, issues and releases: {mono('github.com/LexLongcoding/BlackLightChorus')}"),
]

doc.build(story)
print("wrote", OUT)
