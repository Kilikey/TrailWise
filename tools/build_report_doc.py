#!/usr/bin/env python3
"""Build the Word report from docs/report/report-draft.md.

Outputs an editable .docx (cover + TOC field + styled body + tables + figures).
A second Word COM pass (tools/build_report_word.ps1) updates the TOC fields and
saves the final .doc/.pdf.
"""
from __future__ import annotations

import re
import sys
from pathlib import Path

from docx import Document
from docx.enum.section import WD_SECTION
from docx.enum.table import WD_TABLE_ALIGNMENT, WD_CELL_VERTICAL_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH, WD_BREAK
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor
from PIL import Image

ROOT = Path(__file__).resolve().parents[1]
SRC = ROOT / "docs" / "report" / "report-draft.md"
OUT_DOCX = ROOT / "docs" / "report" / "report.docx"

TITLE = "行迹 TrailWise"
SUBTITLE = "——基于 OpenStreetMap 真实路网的个性化旅游与校园导览系统"
COURSE = "《数据结构》课程设计报告"
MEMBERS = "闭君耀、石同学、王同学"
DATE = "2026 年 12 月 23 日"
REPO = "https://github.com/Kilikey/TrailWise"
ENV = "Windows 11 · C++17 · Qt 6.11.1 · MinGW 13.1 · CMake + Ninja"


def set_east_asia(run_or_style, name: str) -> None:
    rpr = run_or_style._element.get_or_add_rPr()
    rfonts = rpr.find(qn("w:rFonts"))
    if rfonts is None:
        rfonts = OxmlElement("w:rFonts")
        rpr.append(rfonts)
    rfonts.set(qn("w:eastAsia"), name)
    rfonts.set(qn("w:ascii"), name)
    rfonts.set(qn("w:hAnsi"), name)


def set_style_font(style, name: str, size: float, bold: bool = False, color: str = "1D2129") -> None:
    style.font.name = name
    style.font.size = Pt(size)
    style.font.bold = bold
    style.font.color.rgb = RGBColor.from_string(color)
    set_east_asia(style, name)


def setup_styles(doc: Document) -> None:
    styles = doc.styles
    normal = styles["Normal"]
    set_style_font(normal, "微软雅黑", 10.5)
    normal.paragraph_format.line_spacing = 1.35
    normal.paragraph_format.space_after = Pt(3)

    h1 = styles["Heading 1"]
    set_style_font(h1, "微软雅黑", 16, True, "123B63")
    h1.paragraph_format.space_before = Pt(18)
    h1.paragraph_format.space_after = Pt(8)
    h1.paragraph_format.keep_with_next = True

    h2 = styles["Heading 2"]
    set_style_font(h2, "微软雅黑", 13, True, "1F4E79")
    h2.paragraph_format.space_before = Pt(12)
    h2.paragraph_format.space_after = Pt(5)
    h2.paragraph_format.keep_with_next = True

    if "Heading 3" in styles:
        h3 = styles["Heading 3"]
        set_style_font(h3, "微软雅黑", 11.5, True, "1F4E79")
        h3.paragraph_format.space_before = Pt(9)
        h3.paragraph_format.space_after = Pt(4)
        h3.paragraph_format.keep_with_next = True

    cap = styles["Caption"]
    set_style_font(cap, "微软雅黑", 9, False, "666666")
    cap.paragraph_format.alignment = WD_ALIGN_PARAGRAPH.CENTER
    cap.paragraph_format.space_after = Pt(8)


def add_field(paragraph, instr: str) -> None:
    run = paragraph.add_run()
    begin = OxmlElement("w:fldChar")
    begin.set(qn("w:fldCharType"), "begin")
    text = OxmlElement("w:instrText")
    text.set(qn("xml:space"), "preserve")
    text.text = f" {instr} "
    end = OxmlElement("w:fldChar")
    end.set(qn("w:fldCharType"), "end")
    run._r.append(begin)
    run._r.append(text)
    run._r.append(end)


def shade(element, fill: str) -> None:
    pr = element.get_or_add_tcPr() if hasattr(element, "get_or_add_tcPr") else element.get_or_add_pPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    pr.append(shd)


def set_repeat_header(row) -> None:
    tr_pr = row._tr.get_or_add_trPr()
    hdr = OxmlElement("w:tblHeader")
    hdr.set(qn("w:val"), "true")
    tr_pr.append(hdr)


def link_or_plain(text: str) -> str:
    text = re.sub(r"\[([^\]]+)\]\(([^)]+)\)", r"\1", text)
    text = re.sub(r"<(https?://[^>]+)>", r"\1", text)
    return text


def add_runs(paragraph, text: str, bold: bool = False, size: float | None = None,
             color: str | None = None, font: str | None = None) -> None:
    """Tiny inline Markdown renderer: **bold**, `code`, links -> plain text."""
    text = link_or_plain(text)
    parts = re.split(r"(\*\*.*?\*\*|`.*?`)", text)
    for part in parts:
        if not part:
            continue
        is_bold = bold
        is_code = False
        content = part
        if part.startswith("**") and part.endswith("**") and len(part) >= 4:
            content = part[2:-2]
            is_bold = True
        elif part.startswith("`") and part.endswith("`") and len(part) >= 2:
            content = part[1:-1]
            is_code = True
        run = paragraph.add_run(content)
        run.bold = is_bold
        if size is not None:
            run.font.size = Pt(size)
        if color is not None:
            run.font.color.rgb = RGBColor.from_string(color)
        if is_code or font:
            run.font.name = "Consolas"
            set_east_asia(run, font or "微软雅黑")
        else:
            set_east_asia(run, "微软雅黑")


def add_cover(doc: Document) -> None:
    # A4, cover section.
    sec = doc.sections[0]
    sec.page_width, sec.page_height = Cm(21.0), Cm(29.7)
    sec.top_margin = sec.bottom_margin = Cm(2.4)
    sec.left_margin = sec.right_margin = Cm(2.5)

    for _ in range(4):
        doc.add_paragraph()

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = p.add_run(COURSE)
    r.bold = True
    r.font.size = Pt(26)
    r.font.color.rgb = RGBColor.from_string("123B63")
    set_east_asia(r, "微软雅黑")
    p.paragraph_format.space_after = Pt(26)

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = p.add_run(TITLE)
    r.bold = True
    r.font.size = Pt(32)
    r.font.color.rgb = RGBColor.from_string("1677FF")
    set_east_asia(r, "微软雅黑")
    p.paragraph_format.space_after = Pt(10)

    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = p.add_run(SUBTITLE)
    r.font.size = Pt(15)
    r.font.color.rgb = RGBColor.from_string("1D2129")
    set_east_asia(r, "微软雅黑")
    p.paragraph_format.space_after = Pt(50)

    for label, value in (
        ("小组成员", MEMBERS),
        ("完成日期", DATE),
        ("代码仓库", REPO),
        ("运行环境", ENV),
    ):
        p = doc.add_paragraph()
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        p.paragraph_format.space_after = Pt(8)
        a = p.add_run(label + "：")
        a.bold = True
        a.font.size = Pt(12)
        set_east_asia(a, "微软雅黑")
        b = p.add_run(value)
        b.font.size = Pt(12)
        set_east_asia(b, "微软雅黑")

    for _ in range(2):
        doc.add_paragraph()
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = p.add_run("《数据结构》大作业 · 课程设计报告")
    r.font.size = Pt(10.5)
    r.font.color.rgb = RGBColor.from_string("86909C")
    set_east_asia(r, "微软雅黑")


def add_header_footer(doc: Document) -> None:
    sec = doc.add_section(WD_SECTION.NEW_PAGE)
    sec.page_width, sec.page_height = Cm(21.0), Cm(29.7)
    sec.top_margin = sec.bottom_margin = Cm(2.4)
    sec.left_margin = sec.right_margin = Cm(2.5)

    # Start page numbering at 1 for the body section, not counting the cover.
    sect_pr = sec._sectPr
    pg = sect_pr.find(qn("w:pgNumType"))
    if pg is None:
        pg = OxmlElement("w:pgNumType")
        sect_pr.append(pg)
    pg.set(qn("w:start"), "1")

    sec.header.is_linked_to_previous = False
    sec.footer.is_linked_to_previous = False
    hp = sec.header.paragraphs[0]
    hp.alignment = WD_ALIGN_PARAGRAPH.LEFT
    hr = hp.add_run("行迹 TrailWise  ·  《数据结构》课程设计报告")
    hr.font.size = Pt(8.5)
    hr.font.color.rgb = RGBColor.from_string("86909C")
    set_east_asia(hr, "微软雅黑")
    # Bottom border under the header.
    p_pr = hp._p.get_or_add_pPr()
    borders = OxmlElement("w:pBdr")
    bottom = OxmlElement("w:bottom")
    bottom.set(qn("w:val"), "single")
    bottom.set(qn("w:sz"), "6")
    bottom.set(qn("w:space"), "3")
    bottom.set(qn("w:color"), "D9E2F0")
    borders.append(bottom)
    p_pr.append(borders)

    fp = sec.footer.paragraphs[0]
    fp.alignment = WD_ALIGN_PARAGRAPH.CENTER
    for txt in ("第 ",):
        r = fp.add_run(txt)
        r.font.size = Pt(8.5)
        set_east_asia(r, "微软雅黑")
    add_field(fp, "PAGE")
    r = fp.add_run(" 页 / 共 ")
    r.font.size = Pt(8.5)
    set_east_asia(r, "微软雅黑")
    add_field(fp, "NUMPAGES")
    r = fp.add_run(" 页")
    r.font.size = Pt(8.5)
    set_east_asia(r, "微软雅黑")


def add_toc(doc: Document) -> None:
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    r = p.add_run("目  录")
    r.bold = True
    r.font.size = Pt(18)
    r.font.color.rgb = RGBColor.from_string("123B63")
    set_east_asia(r, "微软雅黑")
    p.paragraph_format.space_after = Pt(16)

    # TOC field: levels 1-2, hyperlinks, page numbers.
    p = doc.add_paragraph()
    run = p.add_run()
    begin = OxmlElement("w:fldChar")
    begin.set(qn("w:fldCharType"), "begin")
    instr = OxmlElement("w:instrText")
    instr.set(qn("xml:space"), "preserve")
    instr.text = ' TOC \\o "1-2" \\h \\z \\u '
    separate = OxmlElement("w:fldChar")
    separate.set(qn("w:fldCharType"), "separate")
    placeholder = OxmlElement("w:t")
    placeholder.text = "目录将在 Word 中更新"
    end = OxmlElement("w:fldChar")
    end.set(qn("w:fldCharType"), "end")
    run._r.append(begin)
    run._r.append(instr)
    run._r.append(separate)
    run._r.append(placeholder)
    run._r.append(end)
    p.paragraph_format.space_after = Pt(0)
    doc.add_page_break()


def add_table(doc: Document, rows: list[str]) -> None:
    header = [c.strip() for c in rows[0].strip().strip("|").split("|")]
    body = []
    for raw in rows[1:]:
        if re.match(r"^\s*\|?\s*:?-{2,}", raw):
            continue
        body.append([c.strip() for c in raw.strip().strip("|").split("|")])

    cols = max([len(header)] + [len(r) for r in body]) if body else len(header)
    table = doc.add_table(rows=1 + len(body), cols=cols)
    table.style = "Table Grid"
    table.alignment = WD_TABLE_ALIGNMENT.CENTER
    table.autofit = True

    def fill(cell, text: str, bold: bool = False) -> None:
        cell.text = ""
        p = cell.paragraphs[0]
        p.paragraph_format.space_after = Pt(0)
        p.paragraph_format.line_spacing = 1.05
        add_runs(p, text, bold=bold, size=8.3)
        cell.vertical_alignment = WD_CELL_VERTICAL_ALIGNMENT.CENTER

    for j in range(cols):
        cell = table.rows[0].cells[j]
        fill(cell, header[j] if j < len(header) else "", bold=True)
        shade(cell._tc, "D9EAF7")
    set_repeat_header(table.rows[0])

    for i, row in enumerate(body, start=1):
        for j in range(cols):
            fill(table.rows[i].cells[j], row[j] if j < len(row) else "")

    # Little breathing room after each table.
    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(2)


def add_figure(doc: Document, alt: str, rel: str) -> None:
    path = (SRC.parent / rel).resolve()
    if not path.exists():
        p = doc.add_paragraph(f"[missing image: {rel}]")
        p.alignment = WD_ALIGN_PARAGRAPH.CENTER
        return
    # Fit to A4 text width; avoid upscaling small images.
    with Image.open(path) as im:
        width_px = im.width
    max_width = Cm(14.8)
    insert_width = max_width
    # 1800px screenshots look right at ~14.8cm; small images stay reasonable.
    if width_px < 700:
        insert_width = None  # python-docx keeps original size
    p = doc.add_paragraph()
    p.alignment = WD_ALIGN_PARAGRAPH.CENTER
    p.paragraph_format.space_before = Pt(3)
    p.paragraph_format.space_after = Pt(2)
    p.paragraph_format.keep_with_next = True
    run = p.add_run()
    if insert_width is not None:
        run.add_picture(str(path), width=insert_width)
    else:
        run.add_picture(str(path))
    cap = doc.add_paragraph(alt, style="Caption")
    cap.alignment = WD_ALIGN_PARAGRAPH.CENTER


def add_bullet(doc: Document, text: str, level: int = 0) -> None:
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.62 + 0.5 * level)
    p.paragraph_format.first_line_indent = Cm(-0.35)
    p.paragraph_format.space_after = Pt(2)
    marker = "• " if level == 0 else "– "
    add_runs(p, marker + text)


def add_numbered(doc: Document, text: str) -> None:
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.62)
    p.paragraph_format.first_line_indent = Cm(-0.45)
    p.paragraph_format.space_after = Pt(2)
    add_runs(p, text)


def add_quote(doc: Document, lines: list[str]) -> None:
    text = " ".join(x[1:].strip() if x.startswith(">") else x for x in lines)
    p = doc.add_paragraph()
    p.paragraph_format.left_indent = Cm(0.55)
    p.paragraph_format.right_indent = Cm(0.35)
    p.paragraph_format.space_before = Pt(3)
    p.paragraph_format.space_after = Pt(5)
    add_runs(p, text, size=9.5, color="4E5969")
    # left border
    p_pr = p._p.get_or_add_pPr()
    p_bdr = OxmlElement("w:pBdr")
    left = OxmlElement("w:left")
    left.set(qn("w:val"), "single")
    left.set(qn("w:sz"), "12")
    left.set(qn("w:space"), "8")
    left.set(qn("w:color"), "8FB8F5")
    p_bdr.append(left)
    p_pr.append(p_bdr)


def add_code(doc: Document, lines: list[str]) -> None:
    for line in lines:
        p = doc.add_paragraph()
        p.paragraph_format.left_indent = Cm(0.5)
        p.paragraph_format.space_after = Pt(0)
        p.paragraph_format.line_spacing = 1.0
        r = p.add_run(line if line else " ")
        r.font.name = "Consolas"
        r.font.size = Pt(8.8)
        set_east_asia(r, "微软雅黑")
        p_pr = p._p.get_or_add_pPr()
        shd = OxmlElement("w:shd")
        shd.set(qn("w:val"), "clear")
        shd.set(qn("w:color"), "auto")
        shd.set(qn("w:fill"), "F2F4F8")
        p_pr.append(shd)
    # spacer after block
    p = doc.add_paragraph()
    p.paragraph_format.space_after = Pt(2)


def add_body(doc: Document) -> None:
    lines = SRC.read_text(encoding="utf-8").splitlines()
    # Skip the Markdown title/metadata block; cover carries it.
    start = next((i for i, l in enumerate(lines) if l.startswith("## 1 ")), 0)
    i = start
    while i < len(lines):
        line = lines[i].rstrip()
        if line.startswith("## 附："):  # internal checklist, not part of the report
            break
        if not line.strip():
            i += 1
            continue
        if line.strip() == "---":
            i += 1
            continue
        if line.startswith("```"):
            code = []
            i += 1
            while i < len(lines) and not lines[i].startswith("```"):
                code.append(lines[i].rstrip("\n"))
                i += 1
            i += 1
            add_code(doc, code)
            continue
        if line.startswith("!["):
            m = re.match(r"!\[(.*?)\]\((.*?)\)", line)
            if m:
                add_figure(doc, m.group(1), m.group(2))
            i += 1
            continue
        if line.startswith("|") and i + 1 < len(lines) and re.match(r"^\s*\|?\s*:?-{2,}", lines[i + 1]):
            rows = []
            while i < len(lines) and lines[i].lstrip().startswith("|"):
                rows.append(lines[i].rstrip())
                i += 1
            add_table(doc, rows)
            continue
        if line.startswith("#### "):
            p = doc.add_heading(line[5:].strip(), level=3)
            i += 1
            continue
        if line.startswith("### "):
            p = doc.add_heading(line[4:].strip(), level=2)
            i += 1
            continue
        if line.startswith("## "):
            p = doc.add_heading(line[3:].strip(), level=1)
            i += 1
            continue
        if line.startswith("> "):
            q = []
            while i < len(lines) and (lines[i].startswith(">") or not lines[i].strip()):
                if lines[i].startswith(">"):
                    q.append(lines[i].rstrip())
                i += 1
            add_quote(doc, q)
            continue
        m = re.match(r"^(\s*)-\s+(.*)$", line)
        if m:
            level = 1 if len(m.group(1)) >= 2 else 0
            text = m.group(2)
            text = text.replace("[x] ", "☑ ").replace("[ ] ", "☐ ")
            add_bullet(doc, text, level)
            i += 1
            continue
        if re.match(r"^\d+\.\s+", line):
            add_numbered(doc, line)
            i += 1
            continue
        # Ordinary paragraph: collect continuation lines until a structural line.
        buf = [line.strip()]
        i += 1
        while i < len(lines):
            nxt = lines[i]
            if (not nxt.strip() or nxt.startswith(("#", "|", "![", ">", "```", "---")) or
                re.match(r"^\s*-\s+", nxt) or re.match(r"^\d+\.\s+", nxt)):
                break
            buf.append(nxt.strip())
            i += 1
        p = doc.add_paragraph()
        p.paragraph_format.first_line_indent = Cm(0.74)
        p.alignment = WD_ALIGN_PARAGRAPH.JUSTIFY
        add_runs(p, "".join(buf))


def build() -> None:
    doc = Document()
    setup_styles(doc)
    add_cover(doc)
    add_header_footer(doc)
    add_toc(doc)
    add_body(doc)

    # Ask Word to refresh fields on open (the COM pass also does it).
    settings = doc.settings._element
    update = OxmlElement("w:updateFields")
    update.set(qn("w:val"), "true")
    settings.append(update)

    OUT_DOCX.parent.mkdir(parents=True, exist_ok=True)
    doc.save(str(OUT_DOCX))
    print("wrote", OUT_DOCX)


if __name__ == "__main__":
    build()
