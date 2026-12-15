// Builds presentation/Overgrow.pptx: a 3-minute hackathon pitch (5 slides + speaker notes).
const path = require("path");
const pptxgen = require("pptxgenjs");
const { applyTheme } = require(process.env.PPTX_SKILL + "/scripts/apply_theme.js");

const HERE = __dirname;
const SHOT = path.join(HERE, "plugin.png");
const GARDEN = path.join(HERE, "garden.png");
const OUT = path.join(HERE, process.env.ONLY ? "qa/only" + process.env.ONLY + ".pptx" : "Overgrow.pptx");

// Overgrow's own paper-and-crayon palette.
const THEME = {
    name: "Overgrow",
    headFontFace: "Chalkboard SE",
    bodyFontFace: "Arial",
    colors: {
        dk1: "3B2E28", lt1: "FFFFFF", dk2: "4A3A33", lt2: "FFF7E6",
        accent1: "5E9C5A", accent2: "F4968A", accent3: "FFDF85",
        accent4: "A3D6F2", accent5: "CDB8F2", accent6: "F7B3C6",
        hlink: "5E9C5A", folHlink: "8A7569",
    },
};

const ONLY = process.env.ONLY ? Number(process.env.ONLY) : 0;
const want = (n) => ! ONLY || ONLY === n;
const pres = new pptxgen();
pres.layout = "LAYOUT_16x9"; // 10 x 5.625 in
pres.theme = { headFontFace: THEME.headFontFace, bodyFontFace: THEME.bodyFontFace };
pres.title = "Overgrow";
const C = pres.SchemeColor;

pres.defineSlideMaster({
    title: "Dark",
    background: { color: C.text1 },
    objects: [],
});
pres.defineSlideMaster({
    title: "Light",
    background: { color: C.background2 },
    objects: [
        { placeholder: { options: { name: "title", type: "title", x: 0.5, y: 0.3, w: 9, h: 0.8,
                                    fontSize: 32, bold: true, color: C.text2, valign: "middle", margin: 0 },
                         text: "" } },
    ],
});

const shadow = () => ({ type: "outer", color: "3B2E28", opacity: 0.18, blur: 6, offset: 2, angle: 90 });

// --- 1. Title --------------------------------------------------------------------------------
pres.addSection({ title: "Pitch" });
if (want(1)) {
    const s = pres.addSlide({ masterName: "Dark", sectionTitle: "Pitch" });
    s.addText("Overgrow", { x: 0.5, y: 1.2, w: 3.7, h: 1.0, fontFace: THEME.headFontFace, fontSize: 48, bold: true,
                            color: C.background2, margin: 0, isTextBox: true, objectName: "Title" });
    s.addText("A generative audio effect that grows a living soundscape around anything you play",
              { x: 0.5, y: 2.3, w: 3.5, h: 1.2, fontSize: 16, color: C.background2, margin: 0, isTextBox: true,
                objectName: "Tagline" });
    s.addText([
        { text: "Powered by ", options: { color: C.accent3 } },
        { text: "Stable Audio Open Small", options: { color: C.accent3, bold: true } },
        { text: ", running locally", options: { color: C.accent3 } },
    ], { x: 0.5, y: 3.7, w: 3.5, h: 0.6, fontSize: 13, margin: 0, isTextBox: true, objectName: "Powered by" });
    s.addImage({ path: SHOT, x: 4.35, y: 0.92, w: 5.2, h: 3.78, shadow: shadow(), objectName: "Plugin screenshot",
                 altText: "The Overgrow plugin window: an animated hand-drawn garden above crayon-style knobs" });
    s.addNotes("~10 s. Hi, I'm Jade. This is Overgrow: an audio effect that grows a living soundscape around whatever you play. "
             + "Your sound stays untouched; Overgrow adds a layer around it.");
}

// --- 2. How the AI works -----------------------------------------------------------------------
if (want(2)) {
    const s = pres.addSlide({ masterName: "Light", sectionTitle: "Pitch" });
    s.addText("Where the AI comes in", { placeholder: "title" });
    const steps = [
        ["You play", "Any input: voice, synth, guitar, a full track", C.accent4],
        ["Overgrow listens", "Key, dynamics and attacks, in real time", C.accent5],
        ["Stable Audio writes", "Stable Audio Open Small makes new textures, birds and hits on the laptop, while you play", C.accent3],
        ["It grows around you", "Each sound is tuned to your key and mixed on top", C.accent6],
    ];
    const w = 2.0, gap = 0.33, x0 = 0.5, y = 1.45;
    steps.forEach(([head, body, color], i) => {
        const x = x0 + i * (w + gap);
        s.addShape(pres.shapes.ROUNDED_RECTANGLE, { x, y, w, h: 2.7, rectRadius: 0.15, fill: { color: C.background1 },
                                                    line: { color: C.text2, width: 1.5 }, shadow: shadow(), objectName: "Step card " + (i + 1) });
        s.addShape(pres.shapes.OVAL, { x: x + 0.2, y: y + 0.22, w: 0.55, h: 0.55, fill: { color }, line: { color: C.text2, width: 1.5 },
                                       objectName: "Step dot " + (i + 1) });
        s.addText(String(i + 1), { x: x + 0.2, y: y + 0.22, w: 0.55, h: 0.55, align: "center", valign: "middle", fontSize: 18, bold: true,
                                   color: C.text2, fontFace: THEME.headFontFace, margin: 0, isTextBox: true, objectName: "Step number " + (i + 1) });
        s.addText(head, { x: x + 0.2, y: y + 0.88, w: w - 0.4, h: 0.62, fontSize: 15, valign: "top", bold: true, color: C.text2, margin: 0,
                          isTextBox: true, objectName: "Step title " + (i + 1) });
        s.addText(body, { x: x + 0.2, y: y + 1.55, w: w - 0.4, h: 1.05, fontSize: 12, color: C.text2, margin: 0, valign: "top",
                          isTextBox: true, objectName: "Step text " + (i + 1) });
        if (i < steps.length - 1)
            s.addText("→", { x: x + w, y: y + 1.0, w: gap, h: 0.4, align: "center", fontSize: 20, bold: true, color: C.accent1,
                             margin: 0, isTextBox: true, objectName: "Arrow " + (i + 1) });
    });
    s.addText("The effect's raw material is generated live, so it never sounds the same twice.",
              { x: 0.5, y: 4.45, w: 9, h: 0.5, fontSize: 16, italic: true, color: C.accent1, margin: 0, isTextBox: true,
                objectName: "Key message" });
    s.addNotes("~18 s. Where's the AI? Honestly, I'm against generative AI that spits out whole songs. Overgrow uses it "
             + "the other way round: Stable Audio Open Small runs locally on the laptop and only makes raw material, like rain, birdsong "
             + "and little hits. Each sound is tuned to your key and woven around what you play. You stay the musician; the AI is "
             + "part of the instrument, and it never sounds the same twice.");
}

// --- 3. Features -----------------------------------------------------------------------------
if (want(3)) {
    const s = pres.addSlide({ masterName: "Light", sectionTitle: "Pitch" });
    s.addText("What's inside", { placeholder: "title" });
    const items = [
        ["One big knob", "\"Overgrow\" brings every layer in at once", C.accent1],
        ["AI sounds", "Fresh Stable Audio sounds; a little robot builds a creature for each one", C.accent3],
        ["Fuck It Up", "Musical mayhem: stutters, tape stops, bird bursts", C.accent2],
        ["Always in key", "Birdsong and hits are retuned to your key as they play", C.accent4],
        ["Never repeats", "Fresh sounds first, never the same one twice in a row", C.accent5],
        ["A living garden", "Rain, birds and flowers react to the knobs and the sound", C.accent6],
    ];
    const cw = 2.85, ch = 1.45, gx = 0.225, gy = 0.3, x0 = 0.5, y0 = 1.35;
    items.forEach(([head, body, color], i) => {
        const x = x0 + (i % 3) * (cw + gx), y = y0 + Math.floor(i / 3) * (ch + gy);
        s.addShape(pres.shapes.ROUNDED_RECTANGLE, { x, y, w: cw, h: ch, rectRadius: 0.15, fill: { color: C.background1 },
                                                    line: { color: C.text2, width: 1.5 }, shadow: shadow(), objectName: "Feature card " + (i + 1) });
        s.addShape(pres.shapes.OVAL, { x: x + 0.2, y: y + 0.22, w: 0.4, h: 0.4, fill: { color }, line: { color: C.text2, width: 1.5 },
                                       objectName: "Feature dot " + (i + 1) });
        s.addText(head, { x: x + 0.75, y: y + 0.2, w: cw - 0.95, h: 0.45, fontSize: 16, bold: true, color: C.text2, margin: 0,
                          valign: "middle", isTextBox: true, objectName: "Feature title " + (i + 1) });
        s.addText(body, { x: x + 0.2, y: y + 0.75, w: cw - 0.4, h: 0.6, fontSize: 12, color: C.text2, margin: 0, valign: "top",
                          isTextBox: true, objectName: "Feature text " + (i + 1) });
    });
    s.addNotes("~8 s, don't read it all. One big knob does everything; AI sounds arrive while you play, the robot shows each one; "
             + "the Fuck It Up knob messes everything up musically; it's always in key and never repeats. Now let me show you.");
}

// --- 4. Demo ---------------------------------------------------------------------------------
pres.addSection({ title: "Demo" });
if (want(4)) {
    const s = pres.addSlide({ masterName: "Light", sectionTitle: "Demo" });
    s.addText("Live demo", { placeholder: "title" });
    const demos = [
        ["Acoustic guitar loop", "A recorded loop, Overgrow on top", C.accent1],
        ["Live guitar", "Played live through a Scarlett interface", C.accent2],
        ["Porter Robinson", "\"Look at the Sky\": a sparse excerpt, so you hear the effect", C.accent5],
    ];
    const cw = 2.85, gx = 0.225, y = 1.4;
    demos.forEach(([head, body, color], i) => {
        const x = 0.5 + i * (cw + gx);
        s.addShape(pres.shapes.ROUNDED_RECTANGLE, { x, y, w: cw, h: 1.75, rectRadius: 0.15, fill: { color: C.background1 },
                                                    line: { color: C.text2, width: 1.5 }, shadow: shadow(), objectName: "Demo card " + (i + 1) });
        s.addText(String(i + 1), { x: x + 0.2, y: y + 0.15, w: 0.8, h: 0.75, fontSize: 40, bold: true, color, fontFace: THEME.headFontFace,
                                   margin: 0, isTextBox: true, objectName: "Demo number " + (i + 1) });
        s.addText(head, { x: x + 0.2, y: y + 0.9, w: cw - 0.4, h: 0.35, fontSize: 16, bold: true, color: C.text2, margin: 0,
                          isTextBox: true, objectName: "Demo title " + (i + 1) });
        s.addText(body, { x: x + 0.2, y: y + 1.25, w: cw - 0.4, h: 0.45, fontSize: 12, color: C.text2, margin: 0, valign: "top",
                          isTextBox: true, objectName: "Demo text " + (i + 1) });
    });
    s.addImage({ path: GARDEN, x: 0.5, y: 3.45, w: 9, h: 1.75 * 9 / 9, sizing: { type: "cover", w: 9, h: 1.75 },
                 objectName: "Garden strip", altText: "Overgrow's animated garden: tree, pond, flowers and birds" });
    s.addNotes("~2 min 5 s in Ableton. (1) Acoustic loop: start dry, turn the Overgrow knob up slowly, point at the garden reacting. "
             + "(2) Live guitar via the Scarlett: play a few notes, show the birds landing and the key on the bottom line. "
             + "(3) Porter Robinson excerpt: bring it in, then crank Fuck It Up for the last 10 seconds. "
             + "Watch the clock: leave 15 s for the last slide.");
}

// --- 5. Open source --------------------------------------------------------------------------
pres.addSection({ title: "Close" });
if (want(5)) {
    const s = pres.addSlide({ masterName: "Dark", sectionTitle: "Close" });
    s.addText("Free and open source", { x: 0.5, y: 0.45, w: 9, h: 0.8, fontFace: THEME.headFontFace, fontSize: 36, bold: true,
                                        color: C.background2, margin: 0, isTextBox: true, objectName: "Title" });
    s.addText("github.com/Maitre-Mouton/overgrow", { x: 0.5, y: 1.35, w: 9, h: 0.6, fontSize: 26, bold: true, color: C.accent3,
                                                    margin: 0, isTextBox: true, objectName: "Repository",
                                                    hyperlink: { url: "https://github.com/Maitre-Mouton/overgrow" } });
    s.addText("VST3 / AU for macOS  ·  built with JUCE and Stable Audio Open Small  ·  try it, fork it, grow it",
              { x: 0.5, y: 2.05, w: 9, h: 0.45, fontSize: 14, color: C.background2, margin: 0, isTextBox: true, objectName: "Details" });
    s.addImage({ path: GARDEN, x: 0.5, y: 2.8, w: 9, h: 2.3, sizing: { type: "cover", w: 9, h: 2.3 }, shadow: shadow(),
                 objectName: "Garden strip", altText: "Overgrow's animated garden" });
    s.addNotes("~15 s. Overgrow is free and open source, it's on my GitHub right now: github.com/Maitre-Mouton/overgrow. "
             + "Try it, fork it, grow it. Thank you!");
}

(async () => {
    await pres.writeFile({ fileName: OUT });
    await applyTheme(OUT, THEME);
    console.log("wrote " + OUT);
})();
