#!/usr/bin/env python3
"""docs/quick-guide/QUICK-GUIDE*.md -> PDF. Needs WeasyPrint (PYTHONPATH if it
is not installed system-wide). Handles only the Markdown those files use."""
import html
import pathlib
import re

import weasyprint

DIR = pathlib.Path(__file__).resolve().parent.parent / "docs" / "quick-guide"
CSS = """
@page { size: A4; margin: 16mm 17mm 17mm;
  @bottom-left { content: "FOOT"; font: 7.5pt "Liberation Sans"; color: #6b7785 }
  @bottom-right { content: counter(page) " / " counter(pages);
    font: 7.5pt "Liberation Sans"; color: #6b7785 } }
body { font: 9.6pt/1.42 "Liberation Sans", sans-serif; color: #1b2530; margin: 0 }
.cover { background: #151d25; color: #fff; padding: 13mm 10mm 9mm; text-align: center;
  border-bottom: 1.2mm solid #3fa9f5; border-radius: 2mm 2mm 0 0; margin-bottom: 5mm }
.cover .t { font-size: 21pt; font-weight: bold } .cover .c { font-size: 9pt; color: #a9b7c4; margin-top: 2mm }
h2 { font-size: 13pt; color: #17456b; margin: 6mm 0 2mm; break-after: avoid }
h2.page { break-before: page }
p { margin: 1.6mm 0 } ul, ol { margin: 1.5mm 0; padding-left: 6mm } li { margin: .8mm 0 }
table { border-collapse: collapse; width: 100%; margin: 2mm 0 3mm }
th { background: #17456b; color: #fff; text-align: left }
th, td { border: .2mm solid #c3ccd5; padding: 1.1mm 2mm; vertical-align: top }
td:first-child { width: 29% } tr { break-inside: avoid } tr:nth-child(even) td { background: #f2f5f8 }
code { font: 8.4pt "DejaVu Sans Mono"; background: #edf1f5; padding: 0 1mm }
.shots { display: flex; gap: 6mm; margin: 4mm 0; break-inside: avoid }
figure { margin: 0; flex: 1 } figure img { width: 100%; border-radius: 1.5mm }
figcaption { font-size: 8pt; color: #55616d; margin-top: 1mm }
.keep { break-after: avoid }
.end { border-top: .2mm solid #c3ccd5; margin-top: 6mm; padding-top: 2mm; font-size: 8pt; color: #55616d }
"""


def inline(s):
    s = html.escape(s, quote=False)
    s = re.sub(r"`([^`]+)`", r"<code>\1</code>", s)
    s = re.sub(r"\*\*(.+?)\*\*", r"<b>\1</b>", s)
    return re.sub(r"(?<!\w)\*([^*]+)\*", r"<i>\1</i>", s)


def table(rows):
    cells = [[c.strip() for c in r.strip("|").split("|")] for r in rows]
    head = "" if not any(cells[0]) else (
        "<tr>" + "".join(f"<th>{inline(c)}</th>" for c in cells[0]) + "</tr>")
    body = "".join("<tr>" + "".join(f"<td>{inline(c)}</td>" for c in r) + "</tr>"
                   for r in cells[2:])
    return f"<table>{head}{body}</table>"


def convert(text):
    out, title, end = [], "", False
    for block in re.split(r"\n\s*\n", text.strip()):
        lines = block.split("\n")
        first = lines[0]
        if first.startswith("# "):
            title = first[2:]
            out.append(f'<div class="cover"><div class="t">{inline(title)}</div>'
                       '<div class="c">© 2026 Christopher P. Potter</div></div>')
        elif first.startswith("## "):
            brk = ' class="page"' if first.startswith("## 7.") else ""
            out.append(f"<h2{brk}>{inline(first[3:])}</h2>")
        elif first == "---":
            end = True
        elif first.startswith("|"):
            out.append(table(lines))
        elif first.startswith("!["):
            figs = re.findall(r"!\[(.*?)\]\((.*?)\)", block)
            out.append('<div class="shots">' + "".join(
                f'<figure><img src="{src}"><figcaption>{inline(alt)}</figcaption></figure>'
                for alt, src in figs) + "</div>")
        elif re.match(r"- |\d+\. ", first):
            tag = "ul" if first.startswith("- ") else "ol"
            out.append(f"<{tag}>" + "".join(
                "<li>" + inline(re.sub(r"^(- |\d+\. )", "", x)) + "</li>"
                for x in lines) + f"</{tag}>")
        else:
            cls = ' class="end"' if end else (
                ' class="keep"' if re.search(r":\**$", block) else "")
            out.append(f"<p{cls}>{inline(' '.join(lines))}</p>")
    return title, "".join(out)


for name, lang, foot in (("QUICK-GUIDE", "en", "IFR AI ATC — simulation only"),
                         ("QUICK-GUIDE_fr", "fr", "IFR AI ATC — simulation uniquement")):
    title, body = convert((DIR / f"{name}.md").read_text(encoding="utf-8"))
    page = (f'<html lang="{lang}"><head><meta charset="utf-8"><title>{title}</title>'
            '<meta name="author" content="Christopher P. Potter">'
            f'<style>{CSS.replace("FOOT", foot)}</style></head><body>{body}</body></html>')
    weasyprint.HTML(string=page, base_url=str(DIR)).write_pdf(DIR / f"{name}.pdf")
    print("wrote", DIR / f"{name}.pdf")
