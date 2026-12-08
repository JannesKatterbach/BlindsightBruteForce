// Baut den Sketch in index.html ein und macht auf Wunsch eine Einzeldatei ohne kicad-matrix.js daneben
// node baue.js                    -> Sketch in index.html aktualisieren
// node baue.js --einzeln out.html -> zusätzlich alles in eine Datei
const fs = require("fs");
const path = require("path");

const dir = __dirname;
const htmlPfad = path.join(dir, "index.html");
const ino = fs.readFileSync(path.join(dir, "motortest", "motortest.ino"), "utf8");
if (ino.includes("</script")) throw new Error("Sketch darf kein </script enthalten");

let html = fs.readFileSync(htmlPfad, "utf8");
const start = "<!-- SKETCH START -->";
const ende = "<!-- SKETCH END -->";
const a = html.indexOf(start);
const b = html.indexOf(ende);
if (a < 0 || b < a) throw new Error("Marker für den Sketch fehlen");
html = html.slice(0, a + start.length) + '\n<script type="text/plain" id="sketchSrc">\n' + ino + "</script>\n" + html.slice(b);
fs.writeFileSync(htmlPfad, html);
console.log("Sketch eingebaut");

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
