#!/usr/bin/env python3
"""Makes posterity-manual.pdf from manual.md and the numbers in game/src/rules/rules.h.

    python3 docs/manual/make_manual.py            make it
    python3 docs/manual/make_manual.py --check    only say whether the PDF is up to date

Needs a C compiler and Chrome (or CHROME=/path/to/it). The words are all in manual.md.
"""
import hashlib, html, json, os, pathlib, re, shutil, subprocess, sys, tempfile

HERE = pathlib.Path(__file__).resolve().parent
ROOT = HERE.parent.parent
ASSETS, SHOTS = ROOT / "game/assets", ROOT / "docs/demo/shots"
PDF, STAMP = HERE / "posterity-manual.pdf", HERE / "built-from.txt"

SPRITES = {"Settlers": "settler", "Workers": "worker", "Archers": "archer", "Warriors": "warrior", "Spearmen": "spearman", "Horsemen": "horseman",
           "Swordsmen": "swordsman", "Pikemen": "pikeman", "Knights": "knight", "Musketeers": "musketeer", "Riflemen": "rifleman", "Tanks": "tank", "Artillery": "artillery", "War Galley": "war_galley", "Great Person": "great"}
HELPERS = {"Settlers": "Found cities", "Workers": "Improve the land", "Great Person": "Do one great thing", "Caravan": "Trades, or helps a wonder"}
BOATS = ("Galley", "War Galley", "Frigate", "Galleon", "Ironclad", "Transport", "Destroyer", "Battleship", "Carrier")
PLANES = ("Fighter", "Bomber")
LAND = ["Ocean", "Shore", "Grassland", "Plains", "Forest", "Hills", "Mountains"]
BETTER = {"Shore": "Fishery", "Grassland": "Farm", "Plains": "Farm", "Forest": "Lumber camp", "Hills": "Mine"}
# Where the numbers go on the picture of the screen, in percent.
SCREEN, MARKS = "screen.png", [(2.4, 4), (22.5, 4), (54.8, 4), (50, 12.5), (74, 48.5), (61, 78), (31, 95)]


def stop(why):
    sys.exit(f"make_manual: {why}")


# --- The numbers ---

def read_rules():
    with tempfile.TemporaryDirectory() as d:
        tool = pathlib.Path(d) / "tables"
        done = subprocess.run([os.environ.get("CC", "cc"), "-std=gnu11", "-o", tool, HERE / "tables.c"], capture_output=True, text=True)
        if done.returncode: stop("tables.c does not match the rules any more:\n" + done.stderr)
        r = json.loads(subprocess.run([tool], capture_output=True, text=True, check=True).stdout)
    r["RIVER_FOOD"], _, r["RIVER_TRADE"] = r["river"]
    return r


def picture(name):
    file = ASSETS / f"{name}.ci4.png"
    if not file.exists(): stop(f"no picture called {name} in game/assets")
    return f'<img class="sprite" src="{file.as_uri()}">'


def rows(head, body, kind=""):
    out = "".join(f"<th>{c}</th>" for c in head)
    return f'<table class="{kind}"><tr>{out}</tr>' + "".join("<tr>" + "".join(f"<td>{c}</td>" for c in row) + "</tr>" for row in body) + "</table>"


def gives(y):
    return " ".join(f'<span class="y{i}">{n} {word}</span>' for i, (n, word) in enumerate(zip(y, ("food", "prod", "trade"))) if n) or "nothing"


def unit_kind(u):
    if u["name"] in HELPERS: return "helpers"
    return "boats" if u["name"] in BOATS else "planes" if u["name"] in PLANES else "soldiers"


MODERN = "Factory"                          # the first building on the second page of them
TECH_PAGES = ("techs-early", "techs-late", "techs-modern")


def table(name, r):
    if name in ("soldiers", "boats", "planes", "helpers"):
        units = sorted((u for u in r["units"] if unit_kind(u) == name), key=lambda u: u["cost"])
        icon = lambda u: picture(SPRITES.get(u["name"], u["name"].lower()))
        if name == "helpers":
            return rows(["", "Helper", "Moves", "Cost", "Needs", ""], [[icon(u), u["name"], u["moves"], u["cost"] or "", u["tech"], HELPERS[u["name"]]] for u in units], "units")
        if name == "planes":
            return rows(["", "", "Attack", "Defense", "Flies", "Cost", "Needs"], [[icon(u), u["name"], u["attack"], u["defense"], f'{u["range"]} tiles', u["cost"], u["tech"]] for u in units], "units")
        return rows(["", "", "Attack", "Defense", "Moves", "Range", "Cost", "Needs"],
                    [[icon(u), u["name"], u["attack"] or "", u["defense"], u["moves"], u["range"] or "", u["cost"], u["tech"]] for u in units], "units")
    if name in ("buildings", "buildings-modern", "wonders"):
        upkeep = name != "wonders"
        first = next(i for i, b in enumerate(r["buildings"]) if b["name"] == MODERN)
        list_ = r["wonders"] if not upkeep else r["buildings"][:first] if name == "buildings" else r["buildings"][first:]
        return rows(["", "Cost", "Needs"] + (["Gold"] if upkeep else []) + ["What it does"],
                    [[b["name"], b["cost"], b["tech"]] + ([b["upkeep"] or ""] if upkeep else []) + [b["help"]] for b in list_], "buildings" if name == "buildings" else "close")
    if name in TECH_PAGES:
        techs = sorted(r["techs"], key=lambda t: t["cost"])
        new = {t["name"]: [] for t in techs}
        for list_ in ("units", "buildings", "wonders", "ship", "governments"):
            for thing in r[list_]:
                if thing["tech"]: new[thing["tech"]].append(thing["name"])
        new["Masonry"].append("Forts")
        new["Feudalism"].append("Castles")
        new["Engineering"].append(f'+{r["ENGINEERING_MORE"]} production from mines and lumber camps')
        new["Agriculture"].append(f'+{r["AGRICULTURE_MORE"]} food from farms and fisheries')
        new["Printing"].append(f'+{r["PRINTING_MORE"]} trade from trading posts')
        new[r["LEAGUE_TECH"]].append("the Trade League")
        new[r["RIVER_TECH"]].append("rivers are as good as roads")
        new[r["PORT_TECH"]].append("caravans by sea")
        new["Steam"].insert(0, "Railroads")
        new["Feudalism"].append("Squads")
        for good in ("Saltpeter", "Coal", "Oil"): new[r[good.upper() + "_TECH"]].append(f"shows {good.lower()}")
        for t in techs:
            if t["prize"]: new[t["name"]].append(f'<i>first: {t["prize"]}</i>')
        page, each = TECH_PAGES.index(name), -(-len(techs) // len(TECH_PAGES))
        part = techs[page * each:(page + 1) * each]
        return rows(["", "Science", "First learn", "What it gives you"],
                    [[t["name"], t["cost"], ", ".join(n for n in t["needs"] if n), ", ".join(new[t["name"]])] for t in part], "close" if page == 2 else "")
    if name == "peoples":
        return rows(["", "Traits", "As rivals"], [[p["name"], ", ".join(p["traits"]), p["way"]] for p in r["peoples"]], "close")
    if name == "own-units":
        return rows(["", "", "Of the", "What is better"], [[picture(f"own{i}"), u["name"], u["people"], u["better"]] for i, u in enumerate(r["own_units"])], "units")
    if name == "own-buildings":
        return rows(["", "Of the", "What is better"], [[b["name"], b["people"], b["better"]] for b in r["own_buildings"]], "close")
    if name == "traits":
        return rows(["", "What it does", ""], [[t["name"], t["good_at"], f'{t["amount"]}%'] for t in r["traits"]], "close")
    if name == "governments":
        return rows(["", "Needs", "Good", "Bad"], [[g["name"], g["tech"], g["good"], g["bad"]] for g in r["governments"]])
    if name == "land":
        body = []
        for land, (bare, more) in zip(LAND, r["land"]):
            if land in ("Ocean", "Mountains"): continue
            body.append([land, gives(bare), BETTER[land], gives([a + b for a, b in zip(bare, more)])])
        return rows(["", "Gives", "Build a", "Then gives"], body)
    stop(f"no table called {name}")


# --- The words. Only as much Markdown as the manual uses. ---

def inline(text):
    text = html.escape(text, quote=False)
    text = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", text)
    return re.sub(r"\*(.+?)\*", r"<i>\1</i>", text)


def special(line, r, titles):
    kind, _, rest = line[1:-1].partition(" ")
    if kind == "table": return table(rest, r)
    if kind == "contents":
        return '<ol class="contents">' + "".join(f"<li><span>{html.escape(t)}</span><b>{n}</b></li>" for n, t in titles[1:]) + "</ol>"
    if kind == "screen":
        marks = "".join(f'<b style="left:{x}%;top:{y}%">{i + 1}</b>' for i, (x, y) in enumerate(MARKS))
        return f'<div class="screen"><img src="{(SHOTS / SCREEN).as_uri()}">{marks}</div>'
    if kind in ("sprites", "faces"):
        out = ""
        for part in rest.split():
            name, _, words = part.partition(":")
            out += f"<div>{picture(name)}<span>{words.replace('_', ' ')}</span></div>"
        return f'<div class="row {kind}">{out}</div>'
    stop(f"what is {line}?")


def markdown(text, r, titles):
    out = []
    for block in re.split(r"\n\s*\n", text.strip()):
        lines = block.split("\n")
        while lines:
            line = lines[0]
            if line.startswith("## "):
                out.append(f"<h2>{inline(line[3:])}</h2>")
                lines.pop(0)
            elif re.fullmatch(r"\{[a-z][^}]*\}", line):
                out.append(special(line, r, titles))
                lines.pop(0)
            elif m := re.fullmatch(r"!\[(.*)\]\((.+)\)", line):
                file = SHOTS / m[2]
                if not file.exists(): stop(f"no picture {m[2]} in docs/demo/shots")
                out.append(f'<figure><img src="{file.as_uri()}"><figcaption>{inline(m[1])}</figcaption></figure>')
                lines.pop(0)
            elif line.startswith("> "):
                out.append(f'<p class="tip">{inline(" ".join(l[2:] for l in lines))}</p>')
                lines = []
            elif line.startswith("|"):
                cells = [[inline(c.strip()) for c in l.strip("|").split("|")] for l in lines]
                kind = "" if any(cells[0]) else "headless"
                out.append(rows(cells[0], cells[2:], kind))
                lines = []
            elif re.match(r"- |\d+\. ", line):
                tag = "ul" if line.startswith("- ") else "ol"
                out.append(f"<{tag}>" + "".join(f"<li>{inline(re.sub(r'^(- |[0-9]+[.] )', '', l))}</li>" for l in lines) + f"</{tag}>")
                lines = []
            else:
                out.append(f"<p>{inline(' '.join(lines))}</p>")
                lines = []
    return "\n".join(out)


def fill(text, r):
    def number(m):
        if not isinstance(r.get(m[1]), (int, str)): stop(f"manual.md asks for {{{m[1]}}}, which tables.c does not print")
        return str(r[m[1]])
    return re.sub(r"\{([A-Z][A-Z0-9_]*)\}", number, text)


# --- The pages ---

STYLE = """
@page{size:4.75in 6.75in;margin:0}*{box-sizing:border-box;margin:0;padding:0}
body{font:9.5pt/1.38 Palatino,'Palatino Linotype','Book Antiqua',Georgia,serif;color:#2a2036;-webkit-print-color-adjust:exact}
.page{width:4.75in;height:6.75in;position:relative;overflow:hidden;page-break-after:always;background:#f8efd8}
.page:last-child{page-break-after:auto}
header{position:absolute;left:0;right:0;top:0;height:.62in;background:#a8322a;border-bottom:3px solid #f4bd48;box-shadow:0 2px 0 #2a1a2e;display:flex;align-items:center;padding:0 .4in;gap:.1in}
header img{height:.34in;image-rendering:pixelated}h1,h2,th,.contents b,footer{font-family:Superclarendon,Rockwell,'Roboto Slab',Georgia,serif}
h1{font-size:15.5pt;white-space:nowrap;font-weight:900;color:#ffe9a8;text-shadow:0 2px 0 #4a1410}
main{position:absolute;left:.4in;right:.4in;top:.79in;height:5.5in}
main>*{margin-bottom:.1in}main>*:last-child{margin-bottom:0}
h2{font-size:11pt;font-weight:900;color:#a8322a;margin-top:.03in!important;margin-bottom:.03in!important}
ul,ol{padding-left:.17in}li{margin-bottom:.045in}li::marker{color:#a8322a;font-weight:bold}
.tip{background:#2c2260;color:#fff0cc;border-left:4px solid #f4bd48;border-radius:3px;padding:.06in .1in}
table{width:100%;border-collapse:collapse;font-size:8.4pt;line-height:1.25}th{background:#2c2260;color:#ffdf78;font-size:6.8pt;font-weight:900;text-align:left;padding:4px 4px}
td{padding:4px 4px;border-bottom:1px solid #dccba4;vertical-align:middle}tr:nth-child(odd) td{background:#f1e3c0}td:first-child{font-weight:bold}.headless th{display:none}
.close td{padding-top:3px;padding-bottom:3px}
.units td,.units th{padding-left:2px;padding-right:2px}.units td{padding-top:0;padding-bottom:0;height:.32in}.units td:first-child{width:.32in}.units td:nth-child(2){font-weight:bold}.sprite{width:.3in;height:.3in;image-rendering:pixelated;display:block}
.y0{color:#4e7a22}.y1{color:#a34a1c}.y2{color:#86640a}.y0,.y1,.y2{font-weight:bold;white-space:nowrap}
figure{text-align:center}figure img{width:2.55in;border:2px solid #f4bd48;outline:2px solid #2c2260;display:block;margin:2px auto 5px}figcaption{font-size:7.4pt;font-style:italic;color:#5c4a5e}
.row{display:flex;justify-content:space-around;background:#7d9a50;border:2px solid #2c2260;border-radius:4px;padding:3px}.row div{text-align:center;font-size:7pt;font-weight:bold;color:#fff;text-shadow:0 1px 1px #22301a}.row .sprite{width:.44in;height:.44in;margin:auto}
.faces{background:none;border:0;padding:0}.faces div{color:#2a2036;text-shadow:none;font-size:8pt}.faces .sprite{width:.88in;height:.88in;border:2px solid #2c2260;margin-bottom:3px}
.contents{list-style:none;padding:0;columns:2;column-gap:.25in;font-size:9pt}.contents li{display:flex;justify-content:space-between;border-bottom:1px dotted #a88;margin-bottom:.045in;break-inside:avoid}.contents b{color:#a8322a}
.screen{position:relative;width:3.5in;margin:0 auto .1in!important}.screen img{width:100%;display:block;border:2px solid #f4bd48;outline:2px solid #2c2260}.screen b{position:absolute;transform:translate(-50%,-50%);width:.2in;height:.2in;border-radius:50%;background:#f4bd48;color:#2a1a2e;border:1.5px solid #2a1a2e;font:900 7.5pt/.17in Superclarendon,Rockwell,serif;text-align:center}
footer{position:absolute;bottom:.17in;font-size:7.5pt;font-weight:900;color:#a8322a;width:4.75in;padding:0 .4in}.left footer{text-align:left}.right footer{text-align:right}
.cover,.back{background:linear-gradient(#17133c,#3a2358 48%,#a8433f 82%,#e08a44)}.cover img{image-rendering:pixelated;position:absolute;left:50%;transform:translateX(-50%)}
.cover .band{position:absolute;left:0;right:0;bottom:0;height:.78in;background:#a8322a;border-top:4px solid #f4bd48;text-align:center;font:900 14pt/.72in Superclarendon,Rockwell,serif;color:#ffe9a8;letter-spacing:1px;text-shadow:0 2px 0 #4a1410}
.cover p{position:absolute;left:0;right:0;top:1.32in;text-align:center;font:900 9pt Superclarendon,Rockwell,serif;color:#ffdf78;letter-spacing:1px}
"""


def build(r, words):
    parts = re.split(r"^# (.+)$", words, flags=re.M)
    titles = [(i + 2, t.strip()) for i, t in enumerate(parts[1::2])]           # the cover is page 1
    logo, sticker = (ASSETS / "title_logo.ci4.png").as_uri(), (ASSETS / "title_sticker.ci8.png").as_uri()
    pages = [f'<div class="page cover"><img src="{logo}" style="width:4.1in;top:.36in"><p>CITIES ACROSS THE AGES</p>'
             f'<img src="{sticker}" style="width:3.45in;top:1.68in"><div class="band">INSTRUCTION BOOKLET</div></div>']
    icon = picture("great").replace('class="sprite" ', "")
    for (n, title), text in zip(titles, parts[2::2]):
        side = "left" if n % 2 == 0 else "right"
        pages.append(f'<div class="page {side}" data-title="{html.escape(title)}"><header>{icon}<h1>{html.escape(title)}</h1></header><main>{markdown(text, r, titles)}</main><footer>{n}</footer></div>')
    measure = """<script>addEventListener('load',()=>{for(const p of document.querySelectorAll('.page')){const m=p.querySelector('main');if(m){
const end=Math.max(...[...m.children].map(c=>c.getBoundingClientRect().bottom))-m.getBoundingClientRect().top;p.dataset.over=((end-m.clientHeight)/96).toFixed(2);p.dataset.wide=((m.scrollWidth-m.clientWidth)/96).toFixed(2)}}})</script>"""
    return f'<!doctype html><html lang="en"><meta charset="utf-8"><title>Posterity: Instruction Booklet</title><style>{STYLE}</style>{"".join(pages)}{measure}</html>', len(pages)


def chrome():
    names = [os.environ.get("CHROME"), "/Applications/Google Chrome.app/Contents/MacOS/Google Chrome", "google-chrome", "chromium", "chromium-browser"]
    found = next((n for n in names if n and shutil.which(n)), None)
    return found or stop("needs Chrome; set CHROME to where it is")


def main():
    unknown = [a for a in sys.argv[1:] if a not in ("--check", "--room")]
    if unknown: stop(f"I do not know {unknown[0]}. Use --check, --room, or nothing to make the PDF")
    r = read_rules()
    source = (HERE / "manual.md").read_text()
    # What the PDF depends on. The pictures of the screen are left out: they change with every new demo.
    stamp = hashlib.sha256((json.dumps(r, sort_keys=True) + source + pathlib.Path(__file__).read_text()).encode()).hexdigest()
    if "--check" in sys.argv:
        if not PDF.exists() or not STAMP.exists() or STAMP.read_text().strip() != stamp: stop("the manual is out of date. Read manual.md again, then run make_manual.py")
        print("The manual is up to date.")
        return
    words = fill(re.sub(r"<!--.*?-->", "", source, flags=re.S), r)
    page, count = build(r, words)
    with tempfile.TemporaryDirectory() as d:
        file = pathlib.Path(d) / "manual.html"
        file.write_text(page)
        run = [chrome(), "--headless=new", f"--user-data-dir={d}/chrome", "--allow-file-access-from-files", "--virtual-time-budget=8000"]
        seen = subprocess.run(run + ["--dump-dom", file.as_uri()], capture_output=True, text=True, timeout=90).stdout
        long = [(t, float(o), float(w)) for t, o, w in re.findall(r'data-title="([^"]*)" data-over="([-\d.]+)" data-wide="([-\d.]+)"', seen)]
        if len(long) != count - 1: stop("Chrome could not lay out the pages")
        if "--room" in sys.argv: print(*(f"{-o:.2f} {t}" for t, o, _ in long), sep="\n")
        for title, over, wide in long:
            if over > 0: print(f"  Too long by {over:.2f} inches: {html.unescape(title)}")
            if wide > 0: print(f"  Too wide by {wide:.2f} inches: {html.unescape(title)}")
        # Chrome may fail while it closes, after a PDF that is fine: so look at that instead.
        made = pathlib.Path(d) / "manual.pdf"
        subprocess.run(run + ["--no-pdf-header-footer", f"--print-to-pdf={made}", file.as_uri()], capture_output=True, timeout=90)
        if not made.exists() or b"%%EOF" not in made.read_bytes()[-64:]: stop("Chrome did not finish the PDF")
        shutil.copyfile(made, PDF)
    if count % 4: print(f"  {count} pages: a folded booklet needs a multiple of 4")
    if any(over > 0 or wide > 0 for _, over, wide in long): stop("shorten those pages, or start a new one with a # heading")
    STAMP.write_text(stamp + "\n")
    print(f"Made {PDF.relative_to(ROOT)}, {count} pages.")


if __name__ == "__main__":
    main()
