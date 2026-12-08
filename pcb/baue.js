// Baut die Sketche in index.html ein und macht auf Wunsch eine Einzeldatei ohne kicad-matrix.js daneben
// node baue.js                    -> Sketche in index.html aktualisieren
// node baue.js --einzeln out.html -> zusätzlich alles in eine Datei
const fs = require("fs");
const path = require("path");

const dir = __dirname;
const htmlPfad = path.join(dir, "index.html");

// Marker, Script Id und Datei je Sketch
const sketche = [
  { name: "motortest", marker: "SKETCH", id: "sketchSrc" },
  { name: "motortest_direkt", marker: "SKETCH DIREKT", id: "sketchSrcDir" },
  { name: "encodertest", marker: "SKETCH ENCODER", id: "sketchSrcEnc" },
];

let html = fs.readFileSync(htmlPfad, "utf8");
for (const s of sketche) {
  const ino = fs.readFileSync(path.join(dir, s.name, s.name + ".ino"), "utf8");
  if (ino.includes("</script")) throw new Error(s.name + ": Sketch darf kein </script enthalten");
  const start = `<!-- ${s.marker} START -->`;
  const ende = `<!-- ${s.marker} END -->`;
  const a = html.indexOf(start);
  const b = html.indexOf(ende);
  if (a < 0 || b < a) throw new Error("Marker für " + s.name + " fehlen");
  html = html.slice(0, a + start.length) + `\n<script type="text/plain" id="${s.id}">\n` + ino + "</script>\n" + html.slice(b);
  console.log("Sketch eingebaut:", s.name);
}
fs.writeFileSync(htmlPfad, html);

const i = process.argv.indexOf("--einzeln");
if (i > 0) {
  const ziel = process.argv[i + 1];
  const lib = fs.readFileSync(path.join(dir, "kicad-matrix.js"), "utf8");
  const tag = '<script src="kicad-matrix.js"></script>';
  if (!html.includes(tag)) throw new Error("Script Tag für kicad-matrix.js fehlt");
  const einzeln = html.replace(tag, () => "<script>\n" + lib + "\n</script>");
  fs.writeFileSync(ziel, einzeln);
  console.log("Einzeldatei", ziel, einzeln.length, "Zeichen");
}
