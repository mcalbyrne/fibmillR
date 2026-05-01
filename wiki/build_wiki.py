#!/usr/bin/env python3
"""
Build the FibmillR wiki: convert pages/*.md to a navigable static HTML site
in html/. Pure stdlib — no external markdown library needed.

Usage:
    python wiki/build_wiki.py            # build to wiki/html/
    python wiki/build_wiki.py --serve    # build then serve on :8000
"""

from __future__ import annotations

import argparse
import html
import re
import shutil
import sys
from pathlib import Path

# Order of pages in the sidebar. Each entry: (slug, sidebar title)
PAGES = [
    ("home",            "Home"),
    ("installation",    "Installation"),
    ("annotating",      "Annotating Atlases"),
    ("training",        "Training a Model"),
    ("predicting",      "Running Predictions"),
    ("filter-export",   "Filter & Export"),
    ("hpc",             "HPC"),
    ("cli-reference",   "CLI Reference"),
    ("file-formats",    "File Formats"),
    ("troubleshooting", "Troubleshooting"),
    ("glossary",        "Glossary"),
]


# -----------------------------------------------------------------------------
# Minimal Markdown -> HTML converter
# -----------------------------------------------------------------------------
# Handles: fenced code blocks, headings, paragraphs, ordered/unordered lists,
# tables, blockquotes, horizontal rules, **bold**, *italic*, `code`,
# [text](url), ![alt](url) images. No nesting beyond a single list level.

INLINE_CODE_RE = re.compile(r"`([^`\n]+)`")
BOLD_RE        = re.compile(r"\*\*([^*]+)\*\*")
ITALIC_RE      = re.compile(r"(?<!\*)\*([^*\n]+)\*(?!\*)")
LINK_RE        = re.compile(r"\[([^\]]+)\]\(([^)]+)\)")
IMG_RE         = re.compile(r"!\[([^\]]*)\]\(([^)]+)\)")
HR_RE          = re.compile(r"^\s*(?:-{3,}|\*{3,}|_{3,})\s*$")
HEADING_RE     = re.compile(r"^(#{1,6})\s+(.*?)\s*$")
ULIST_RE       = re.compile(r"^\s*[-*]\s+(.*)$")
OLIST_RE       = re.compile(r"^\s*\d+\.\s+(.*)$")
TASK_RE        = re.compile(r"^\s*[-*]\s+\[([ xX])\]\s+(.*)$")
BLOCKQUOTE_RE  = re.compile(r"^>\s?(.*)$")
TABLE_SEP_RE   = re.compile(r"^\s*\|?\s*:?-{3,}:?\s*(\|\s*:?-{3,}:?\s*)+\|?\s*$")


def render_inline(text: str) -> str:
    """Apply inline markdown to a single line/paragraph string."""
    # Images first, before links (otherwise the !-prefix gets eaten by link)
    text = IMG_RE.sub(
        lambda m: f'<img src="{html.escape(m.group(2))}" alt="{html.escape(m.group(1))}">',
        text,
    )
    # Inline code: capture, escape inside, then restore via placeholder so
    # subsequent rules don't mangle backtick content.
    code_holders = []
    def _stash_code(m):
        code_holders.append(html.escape(m.group(1)))
        return f"\x00CODE{len(code_holders) - 1}\x00"
    text = INLINE_CODE_RE.sub(_stash_code, text)

    # Now safe to escape the rest, then re-apply markdown.
    text = html.escape(text, quote=False)
    text = BOLD_RE.sub(r"<strong>\1</strong>", text)
    text = ITALIC_RE.sub(r"<em>\1</em>", text)
    text = LINK_RE.sub(
        lambda m: f'<a href="{m.group(2)}">{m.group(1)}</a>', text
    )

    # Restore code placeholders.
    def _unstash(m):
        return f"<code>{code_holders[int(m.group(1))]}</code>"
    text = re.sub(r"\x00CODE(\d+)\x00", _unstash, text)
    return text


def md_to_html(md: str) -> tuple[str, str]:
    """
    Convert markdown to HTML. Returns (page_title, body_html).
    Page title is the first H1, defaulting to "Untitled".
    """
    lines = md.splitlines()
    out: list[str] = []
    i = 0
    page_title = "Untitled"

    def flush_paragraph(buf: list[str]):
        if not buf:
            return
        text = " ".join(s.strip() for s in buf)
        out.append(f"<p>{render_inline(text)}</p>")

    while i < len(lines):
        line = lines[i]

        # Fenced code block
        m = re.match(r"^```(\w*)\s*$", line)
        if m:
            lang = m.group(1)
            i += 1
            code_lines = []
            while i < len(lines) and not lines[i].startswith("```"):
                code_lines.append(lines[i])
                i += 1
            i += 1  # skip closing ```
            code = html.escape("\n".join(code_lines))
            cls = f' class="lang-{lang}"' if lang else ""
            out.append(f"<pre><code{cls}>{code}</code></pre>")
            continue

        # Blank line
        if line.strip() == "":
            i += 1
            continue

        # Horizontal rule
        if HR_RE.match(line):
            out.append("<hr>")
            i += 1
            continue

        # Heading
        m = HEADING_RE.match(line)
        if m:
            level = len(m.group(1))
            text = render_inline(m.group(2))
            if level == 1 and page_title == "Untitled":
                page_title = m.group(2).strip()
            out.append(f"<h{level}>{text}</h{level}>")
            i += 1
            continue

        # Blockquote (single-line aware)
        if BLOCKQUOTE_RE.match(line):
            quote_lines = []
            while i < len(lines) and BLOCKQUOTE_RE.match(lines[i]):
                quote_lines.append(BLOCKQUOTE_RE.match(lines[i]).group(1))
                i += 1
            inner = render_inline(" ".join(s.strip() for s in quote_lines))
            out.append(f"<blockquote>{inner}</blockquote>")
            continue

        # Table: header | --- | row ...
        if "|" in line and i + 1 < len(lines) and TABLE_SEP_RE.match(lines[i + 1]):
            header_cells = [c.strip() for c in line.strip().strip("|").split("|")]
            i += 2  # skip header + separator
            rows = []
            while i < len(lines) and "|" in lines[i] and lines[i].strip():
                cells = [c.strip() for c in lines[i].strip().strip("|").split("|")]
                rows.append(cells)
                i += 1
            tbl = ["<table>", "<thead><tr>"]
            for h in header_cells:
                tbl.append(f"<th>{render_inline(h)}</th>")
            tbl.append("</tr></thead><tbody>")
            for r in rows:
                tbl.append("<tr>")
                for c in r:
                    tbl.append(f"<td>{render_inline(c)}</td>")
                tbl.append("</tr>")
            tbl.append("</tbody></table>")
            out.append("".join(tbl))
            continue

        # Task list (recognize before generic ulist)
        if TASK_RE.match(line):
            tag = "ul"
            items_html = []
            while i < len(lines) and TASK_RE.match(lines[i]):
                tm = TASK_RE.match(lines[i])
                checked = tm.group(1).lower() == "x"
                box = '<input type="checkbox" disabled' + (" checked" if checked else "") + ">"
                items_html.append(
                    f'<li class="task">{box} {render_inline(tm.group(2))}</li>'
                )
                i += 1
            out.append(f'<{tag} class="task-list">' + "".join(items_html) + f"</{tag}>")
            continue

        # Unordered list
        if ULIST_RE.match(line):
            items = []
            while i < len(lines) and ULIST_RE.match(lines[i]):
                items.append(
                    f"<li>{render_inline(ULIST_RE.match(lines[i]).group(1))}</li>"
                )
                i += 1
            out.append("<ul>" + "".join(items) + "</ul>")
            continue

        # Ordered list
        if OLIST_RE.match(line):
            items = []
            while i < len(lines) and OLIST_RE.match(lines[i]):
                items.append(
                    f"<li>{render_inline(OLIST_RE.match(lines[i]).group(1))}</li>"
                )
                i += 1
            out.append("<ol>" + "".join(items) + "</ol>")
            continue

        # Paragraph: collect until blank/structural line
        para = [line]
        i += 1
        while i < len(lines):
            nxt = lines[i]
            if (
                nxt.strip() == ""
                or HEADING_RE.match(nxt)
                or HR_RE.match(nxt)
                or ULIST_RE.match(nxt)
                or OLIST_RE.match(nxt)
                or BLOCKQUOTE_RE.match(nxt)
                or nxt.startswith("```")
                or ("|" in nxt and i + 1 < len(lines) and TABLE_SEP_RE.match(lines[i + 1]))
            ):
                break
            para.append(nxt)
            i += 1
        flush_paragraph(para)

    return page_title, "\n".join(out)


# -----------------------------------------------------------------------------
# Site template
# -----------------------------------------------------------------------------

CSS = """
:root {
    --bg: #fafafa;
    --fg: #1f2328;
    --muted: #57606a;
    --accent: #1f6feb;
    --code-bg: #f3f3f3;
    --border: #d0d7de;
    --sidebar-bg: #ffffff;
    --sidebar-active: #ddf4ff;
    --sidebar-hover: #f6f8fa;
}
* { box-sizing: border-box; }
html, body { margin: 0; padding: 0; }
body {
    font-family: -apple-system, BlinkMacSystemFont, "Segoe UI", "Helvetica Neue", Arial, sans-serif;
    color: var(--fg);
    background: var(--bg);
    line-height: 1.55;
    -webkit-font-smoothing: antialiased;
}
.layout {
    display: grid;
    grid-template-columns: 260px 1fr;
    min-height: 100vh;
}
aside.sidebar {
    background: var(--sidebar-bg);
    border-right: 1px solid var(--border);
    padding: 1.5rem 1rem;
    position: sticky;
    top: 0;
    align-self: start;
    height: 100vh;
    overflow-y: auto;
}
aside.sidebar h2 {
    margin: 0 0 1rem 0;
    font-size: 1.1rem;
    color: var(--fg);
    letter-spacing: 0.01em;
}
aside.sidebar h2 a {
    color: inherit;
    text-decoration: none;
}
aside.sidebar h2 small {
    color: var(--muted);
    font-weight: normal;
    font-size: 0.7rem;
    display: block;
    margin-top: 0.15rem;
    text-transform: uppercase;
    letter-spacing: 0.08em;
}
aside.sidebar nav { display: flex; flex-direction: column; gap: 0.15rem; }
aside.sidebar nav a {
    color: var(--fg);
    text-decoration: none;
    padding: 0.4rem 0.6rem;
    border-radius: 4px;
    font-size: 0.95rem;
}
aside.sidebar nav a:hover { background: var(--sidebar-hover); }
aside.sidebar nav a.active {
    background: var(--sidebar-active);
    color: var(--accent);
    font-weight: 500;
}
main {
    padding: 2.5rem 3rem;
    max-width: 880px;
    width: 100%;
}
main h1 { font-size: 2rem; margin-top: 0; line-height: 1.2; }
main h2 { font-size: 1.4rem; margin-top: 2rem; border-bottom: 1px solid var(--border); padding-bottom: 0.3rem; }
main h3 { font-size: 1.1rem; margin-top: 1.6rem; }
main h4 { font-size: 1rem; margin-top: 1.2rem; color: var(--muted); }
main a { color: var(--accent); text-decoration: none; }
main a:hover { text-decoration: underline; }
main p { margin: 0.6rem 0; }
main ul, main ol { padding-left: 1.6rem; margin: 0.6rem 0; }
main li { margin: 0.2rem 0; }
main code {
    background: var(--code-bg);
    padding: 0.1rem 0.35rem;
    border-radius: 3px;
    font-family: ui-monospace, SFMono-Regular, "SF Mono", Menlo, Consolas, monospace;
    font-size: 0.9em;
}
main pre {
    background: #0d1117;
    color: #e6edf3;
    padding: 1rem 1.1rem;
    border-radius: 6px;
    overflow-x: auto;
    margin: 0.8rem 0;
}
main pre code { background: transparent; color: inherit; padding: 0; font-size: 0.875rem; }
main blockquote {
    margin: 1rem 0;
    padding: 0.6rem 1rem;
    border-left: 3px solid var(--accent);
    background: #f6f8fa;
    color: var(--muted);
    border-radius: 0 4px 4px 0;
}
main blockquote strong { color: var(--fg); }
main hr { border: 0; border-top: 1px solid var(--border); margin: 2rem 0; }
main table {
    border-collapse: collapse;
    margin: 1rem 0;
    width: 100%;
    font-size: 0.92rem;
}
main th, main td {
    border: 1px solid var(--border);
    padding: 0.45rem 0.7rem;
    text-align: left;
    vertical-align: top;
}
main th { background: #f6f8fa; font-weight: 600; }
main tr:nth-child(even) td { background: #fafbfc; }
main img { max-width: 100%; }
main .task-list { list-style: none; padding-left: 0; }
main .task-list li.task { padding: 0.1rem 0; }
main .task-list li.task input { margin-right: 0.5rem; }

footer.page-footer {
    margin-top: 3rem;
    padding-top: 1rem;
    border-top: 1px solid var(--border);
    color: var(--muted);
    font-size: 0.85rem;
    display: flex;
    justify-content: space-between;
}

@media (max-width: 760px) {
    .layout { grid-template-columns: 1fr; }
    aside.sidebar {
        position: static;
        height: auto;
        border-right: 0;
        border-bottom: 1px solid var(--border);
    }
    main { padding: 1.5rem; }
}
"""

PAGE_TEMPLATE = """<!doctype html>
<html lang="en">
<head>
<meta charset="utf-8">
<meta name="viewport" content="width=device-width, initial-scale=1">
<title>{title} · FibmillR Wiki</title>
<link rel="stylesheet" href="style.css">
</head>
<body>
<div class="layout">
<aside class="sidebar">
<h2><a href="home.html">FibmillR<small>User Wiki</small></a></h2>
<nav>
{nav}
</nav>
</aside>
<main>
{body}
<footer class="page-footer">
<span>{prev_link}</span>
<span>{next_link}</span>
</footer>
</main>
</div>
</body>
</html>
"""


def build_nav(active_slug: str) -> str:
    items = []
    for slug, title in PAGES:
        cls = ' class="active"' if slug == active_slug else ""
        items.append(f'<a href="{slug}.html"{cls}>{html.escape(title)}</a>')
    return "\n".join(items)


def build():
    root = Path(__file__).resolve().parent
    pages_dir = root / "pages"
    out_dir = root / "html"

    if not pages_dir.is_dir():
        sys.exit(f"error: {pages_dir} not found")

    out_dir.mkdir(exist_ok=True)
    (out_dir / "style.css").write_text(CSS)

    # Sanity-check: every page in PAGES has a source file.
    missing = [slug for slug, _ in PAGES if not (pages_dir / f"{slug}.md").is_file()]
    if missing:
        sys.exit(f"error: missing pages/{m}.md for: {missing}")

    for idx, (slug, sidebar_title) in enumerate(PAGES):
        src = (pages_dir / f"{slug}.md").read_text()
        page_title, body = md_to_html(src)

        # prev/next nav
        prev_link = ""
        next_link = ""
        if idx > 0:
            prev_slug, prev_title = PAGES[idx - 1]
            prev_link = f'&larr; <a href="{prev_slug}.html">{html.escape(prev_title)}</a>'
        if idx < len(PAGES) - 1:
            next_slug, next_title = PAGES[idx + 1]
            next_link = f'<a href="{next_slug}.html">{html.escape(next_title)}</a> &rarr;'

        page_html = PAGE_TEMPLATE.format(
            title=html.escape(page_title),
            nav=build_nav(slug),
            body=body,
            prev_link=prev_link,
            next_link=next_link,
        )
        (out_dir / f"{slug}.html").write_text(page_html)

    # index.html → home
    index_redirect = """<!doctype html><meta charset="utf-8">
<meta http-equiv="refresh" content="0; url=home.html">
<link rel="canonical" href="home.html">
<title>FibmillR Wiki</title>
"""
    (out_dir / "index.html").write_text(index_redirect)

    print(f"Built {len(PAGES)} pages into {out_dir}")
    print(f"Open: file://{out_dir / 'index.html'}")


def serve(port: int = 8000):
    import http.server
    import socketserver
    import os

    out_dir = Path(__file__).resolve().parent / "html"
    if not out_dir.is_dir():
        sys.exit("error: html/ not found — run without --serve first")
    os.chdir(out_dir)
    handler = http.server.SimpleHTTPRequestHandler
    with socketserver.TCPServer(("", port), handler) as httpd:
        print(f"Serving wiki at http://localhost:{port}/  (Ctrl+C to stop)")
        try:
            httpd.serve_forever()
        except KeyboardInterrupt:
            pass


def main():
    p = argparse.ArgumentParser(description="Build the FibmillR wiki.")
    p.add_argument("--serve", action="store_true", help="Serve html/ on :8000 after building")
    p.add_argument("--port", type=int, default=8000)
    p.add_argument("--clean", action="store_true", help="Wipe html/ before building")
    args = p.parse_args()

    if args.clean:
        out_dir = Path(__file__).resolve().parent / "html"
        if out_dir.exists():
            shutil.rmtree(out_dir)

    build()
    if args.serve:
        serve(args.port)


if __name__ == "__main__":
    main()
