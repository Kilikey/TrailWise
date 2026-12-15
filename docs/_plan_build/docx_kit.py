# -*- coding: utf-8 -*-
"""极简 python-docx 排版工具：封面、标题、正文、表格、代码块、页眉页脚。"""

from docx import Document
from docx.enum.table import WD_TABLE_ALIGNMENT
from docx.enum.text import WD_ALIGN_PARAGRAPH
from docx.oxml import OxmlElement
from docx.oxml.ns import qn
from docx.shared import Cm, Pt, RGBColor

CN_BODY = "宋体"
CN_HEAD = "黑体"
LATIN = "Times New Roman"
MONO = "Consolas"
NAVY = RGBColor(0x1B, 0x2F, 0x4C)
BLUE = RGBColor(0x1F, 0x4E, 0x79)
GREY = RGBColor(0x55, 0x5F, 0x6B)


def font(run, size=10.5, bold=False, color=None, east=CN_BODY, latin=LATIN, italic=False):
    run.font.name = latin
    run.font.size = Pt(size)
    run.bold = bold
    run.italic = italic
    if color is not None:
        run.font.color.rgb = color
    rpr = run._element.get_or_add_rPr()
    rf = rpr.find(qn("w:rFonts"))
    if rf is None:
        rf = OxmlElement("w:rFonts")
        rpr.append(rf)
    rf.set(qn("w:ascii"), latin)
    rf.set(qn("w:hAnsi"), latin)
    rf.set(qn("w:eastAsia"), east)


def _shade(cell, fill):
    tcpr = cell._tc.get_or_add_tcPr()
    shd = OxmlElement("w:shd")
    shd.set(qn("w:val"), "clear")
    shd.set(qn("w:color"), "auto")
    shd.set(qn("w:fill"), fill)
    tcpr.append(shd)


def _table_borders(table, color="B7C3D3", sz=4):
    tblpr = table._tbl.tblPr
    borders = OxmlElement("w:tblBorders")
    for edge in ("top", "left", "bottom", "right", "insideH", "insideV"):
        el = OxmlElement("w:" + edge)
        el.set(qn("w:val"), "single")
        el.set(qn("w:sz"), str(sz))
        el.set(qn("w:space"), "0")
        el.set(qn("w:color"), color)
        borders.append(el)
    tblpr.append(borders)


def _cell_margins(table, top=40, bottom=40, left=80, right=80):
    tblpr = table._tbl.tblPr
    mar = OxmlElement("w:tblCellMar")
    for tag, val in (("top", top), ("left", left), ("bottom", bottom), ("right", right)):
        el = OxmlElement("w:" + tag)
        el.set(qn("w:w"), str(val))
        el.set(qn("w:type"), "dxa")
        mar.append(el)
    tblpr.append(mar)


def _bottom_border(par, color="1F4E79", sz=8):
    ppr = par._p.get_or_add_pPr()
    pbdr = OxmlElement("w:pBdr")
    bottom = OxmlElement("w:bottom")
    bottom.set(qn("w:val"), "single")
    bottom.set(qn("w:sz"), str(sz))
    bottom.set(qn("w:space"), "6")
    bottom.set(qn("w:color"), color)
    pbdr.append(bottom)
    ppr.append(pbdr)


def _field(par, instr, size=8.5):
    run = par.add_run()
    font(run, size, False, GREY)
    begin = OxmlElement("w:fldChar")
    begin.set(qn("w:fldCharType"), "begin")
    text = OxmlElement("w:instrText")
    text.set(qn("xml:space"), "preserve")
    text.text = instr
    sep = OxmlElement("w:fldChar")
    sep.set(qn("w:fldCharType"), "separate")
    t = OxmlElement("w:t")
    t.text = "1"
    end = OxmlElement("w:fldChar")
    end.set(qn("w:fldCharType"), "end")
    r = run._r
    r.append(begin)
    r.append(text)
    r.append(sep)
    r.append(t)
    r.append(end)


class Builder:
    def __init__(self, path):
        self.path = path
        self.doc = Document()
        sec = self.doc.sections[0]
        sec.page_width = Cm(21.0)
        sec.page_height = Cm(29.7)
        sec.top_margin = Cm(2.5)
        sec.bottom_margin = Cm(2.2)
        sec.left_margin = Cm(2.4)
        sec.right_margin = Cm(2.2)
        sec.header_distance = Cm(1.3)
        sec.footer_distance = Cm(1.1)
        sec.different_first_page_header_footer = True

        style = self.doc.styles["Normal"]
        style.font.name = LATIN
        style.font.size = Pt(10.5)
        style.element.rPr.rFonts.set(qn("w:eastAsia"), CN_BODY)
        style.paragraph_format.line_spacing = 1.35
        style.paragraph_format.space_after = Pt(4)

        self._header_footer()

    # ---------------- header / footer ----------------
    def _header_footer(self):
        sec = self.doc.sections[0]
        hp = sec.header.paragraphs[0]
        hp.alignment = WD_ALIGN_PARAGRAPH.RIGHT
        r = hp.add_run("《数据结构》大作业 · 执行计划书 v2")
        font(r, 8.5, False, GREY)

        fp = sec.footer.paragraphs[0]
        fp.alignment = WD_ALIGN_PARAGRAPH.CENTER
        r = fp.add_run("第 ")
        font(r, 8.5, False, GREY)
        _field(fp, "PAGE")
        r = fp.add_run(" 页 · 共 ")
        font(r, 8.5, False, GREY)
        _field(fp, "NUMPAGES")
        r = fp.add_run(" 页")
        font(r, 8.5, False, GREY)

    # ---------------- text helpers ----------------
    def rich(self, par, text, size=10.5, bold=False, color=None, east=CN_BODY):
        s = str(text)
        if s.count("`") % 2:
            print("[warn] odd backticks in:", s[:70])
        for i, part in enumerate(s.split("**")):
            if not part:
                continue
            b = bold or i % 2 == 1
            for j, seg in enumerate(part.split("`")):
                if not seg:
                    continue
                r = par.add_run(seg)
                if j % 2 == 1:   # 行内代码
                    font(r, max(7.5, size - 0.5), b, color, east=east, latin=MONO)
                else:
                    font(r, size, b, color, east=east)

    def p(self, text="", size=10.5, bold=False, color=None, indent=True, space_after=4, align=None):
        par = self.doc.add_paragraph()
        if indent:
            par.paragraph_format.first_line_indent = Pt(size * 2)
        par.paragraph_format.space_after = Pt(space_after)
        if align is not None:
            par.alignment = align
        self.rich(par, text, size, bold, color)
        return par

    def small(self, text, size=9, color=GREY):
        par = self.doc.add_paragraph()
        par.paragraph_format.space_after = Pt(4)
        self.rich(par, text, size, False, color)
        return par

    def spacer(self, pt=4):
        par = self.doc.add_paragraph()
        par.paragraph_format.space_before = Pt(0)
        par.paragraph_format.space_after = Pt(pt)
        r = par.add_run("")
        font(r, 1)

    def h1(self, text):
        par = self.doc.add_paragraph(style="Heading 1")
        r = par.add_run(text)
        font(r, 16, True, NAVY, east=CN_HEAD)
        par.paragraph_format.space_before = Pt(14)
        par.paragraph_format.space_after = Pt(7)
        par.paragraph_format.keep_with_next = True
        _bottom_border(par)
        return par

    def h2(self, text):
        par = self.doc.add_paragraph(style="Heading 2")
        r = par.add_run(text)
        font(r, 12.5, True, BLUE, east=CN_HEAD)
        par.paragraph_format.space_before = Pt(10)
        par.paragraph_format.space_after = Pt(4)
        par.paragraph_format.keep_with_next = True
        return par

    def h3(self, text):
        par = self.doc.add_paragraph(style="Heading 3")
        r = par.add_run(text)
        font(r, 11, True, NAVY, east=CN_HEAD)
        par.paragraph_format.space_before = Pt(7)
        par.paragraph_format.space_after = Pt(3)
        par.paragraph_format.keep_with_next = True
        return par

    def bullets(self, items, size=10.5):
        for it in items:
            par = self.doc.add_paragraph(style="List Bullet")
            par.paragraph_format.space_after = Pt(1.5)
            par.paragraph_format.line_spacing = 1.3
            self.rich(par, it, size)

    def steps(self, items, size=10.5):
        for i, it in enumerate(items, 1):
            par = self.doc.add_paragraph()
            par.paragraph_format.left_indent = Cm(0.75)
            par.paragraph_format.first_line_indent = Cm(-0.55)
            par.paragraph_format.space_after = Pt(2)
            par.paragraph_format.line_spacing = 1.3
            self.rich(par, "%d. %s" % (i, it), size)

    def check(self, items, size=10):
        for it in items:
            par = self.doc.add_paragraph()
            par.paragraph_format.left_indent = Cm(0.3)
            par.paragraph_format.space_after = Pt(1.5)
            self.rich(par, "□  " + it, size)

    # ---------------- tables ----------------
    def table(self, caption, headers, rows, widths=None, font_size=8.5, header_fill="DCE6F2",
              first_col_bold=False, align_center=False):
        if caption:
            cp = self.doc.add_paragraph()
            cp.alignment = WD_ALIGN_PARAGRAPH.CENTER
            cp.paragraph_format.space_before = Pt(5)
            cp.paragraph_format.space_after = Pt(2)
            cp.paragraph_format.keep_with_next = True
            r = cp.add_run(caption)
            font(r, 8.8, True, GREY, east=CN_HEAD)

        t = self.doc.add_table(rows=1, cols=len(headers))
        t.alignment = WD_TABLE_ALIGNMENT.CENTER
        t.autofit = False
        _table_borders(t)
        _cell_margins(t)

        head = t.rows[0]
        trpr = head._tr.get_or_add_trPr()
        th = OxmlElement("w:tblHeader")
        th.set(qn("w:val"), "true")
        trpr.append(th)
        for j, text in enumerate(headers):
            cell = head.cells[j]
            _shade(cell, header_fill)
            par = cell.paragraphs[0]
            par.alignment = WD_ALIGN_PARAGRAPH.CENTER
            par.paragraph_format.space_after = Pt(0)
            self.rich(par, text, font_size, True, NAVY, east=CN_HEAD)

        for row in rows:
            cells = t.add_row().cells
            for j, val in enumerate(row):
                par = cells[j].paragraphs[0]
                par.paragraph_format.space_after = Pt(0)
                par.paragraph_format.line_spacing = 1.15
                if align_center:
                    par.alignment = WD_ALIGN_PARAGRAPH.CENTER
                self.rich(par, val, font_size, first_col_bold and j == 0)

        for row in t.rows:
            trpr = row._tr.get_or_add_trPr()
            trpr.append(OxmlElement("w:cantSplit"))

        if widths:
            for i, w in enumerate(widths):
                if i < len(t.columns):
                    for cell in t.columns[i].cells:
                        cell.width = Cm(w)
        self.spacer(3)
        return t

    # ---------------- code ----------------
    def code(self, text, size=7.6):
        t = self.doc.add_table(rows=1, cols=1)
        t.alignment = WD_TABLE_ALIGNMENT.CENTER
        _table_borders(t, color="D3DAE3", sz=4)
        _cell_margins(t, 60, 60, 85, 85)
        cell = t.rows[0].cells[0]
        _shade(cell, "F5F7FA")
        lines = text.split("\n")
        par = cell.paragraphs[0]
        for i, line in enumerate(lines):
            if i:
                par = cell.add_paragraph()
            par.paragraph_format.space_after = Pt(0)
            par.paragraph_format.line_spacing = 1.0
            par.paragraph_format.first_line_indent = Pt(0)
            r = par.add_run(line if line else " ")
            font(r, size, False, None, east=CN_BODY, latin=MONO)
        self.spacer(4)

    # ---------------- cover ----------------
    def cover(self):
        for _ in range(3):
            par = self.doc.add_paragraph()
            par.paragraph_format.space_after = Pt(0)

        par = self.doc.add_paragraph()
        par.alignment = WD_ALIGN_PARAGRAPH.CENTER
        r = par.add_run("《数据结构》课程大作业")
        font(r, 15, True, GREY, east=CN_HEAD)

        par = self.doc.add_paragraph()
        par.alignment = WD_ALIGN_PARAGRAPH.CENTER
        par.paragraph_format.space_before = Pt(18)
        r = par.add_run("执 行 计 划 书")
        font(r, 30, True, NAVY, east=CN_HEAD)

        par = self.doc.add_paragraph()
        par.alignment = WD_ALIGN_PARAGRAPH.CENTER
        par.paragraph_format.space_before = Pt(4)
        r = par.add_run("v2 · 200 场景冲刺与三人分工")
        font(r, 16, True, BLUE, east=CN_HEAD)

        par = self.doc.add_paragraph()
        par.alignment = WD_ALIGN_PARAGRAPH.CENTER
        par.paragraph_format.space_before = Pt(14)
        _bottom_border(par, "1F4E79", 10)

        for text, size in (
            ("从 2 个真实场景到 210 个场景：数据管线、三人分工与里程碑", 10.5),
            ("", 10.5),
            ("组员：闭君耀（组长） · 石同学 · 王同学", 11),
            ("日期：2026 年 12 月 15 日", 11),
        ):
            par = self.doc.add_paragraph()
            par.alignment = WD_ALIGN_PARAGRAPH.CENTER
            par.paragraph_format.space_before = Pt(2)
            self.rich(par, text, size, False, GREY if text == "" else None)

        par = self.doc.add_paragraph()
        par.alignment = WD_ALIGN_PARAGRAPH.CENTER
        par.paragraph_format.space_before = Pt(30)
        self.rich(par, "依据：《数据结构大作业》PPT 第 6–9、10–19、25–26、31 页", 9, False, GREY)
        par = self.doc.add_paragraph()
        par.alignment = WD_ALIGN_PARAGRAPH.CENTER
        self.rich(par, "前一版：《项目计划书》v1（2026-11-27）", 9, False, GREY)

        self.doc.add_page_break()

    def save(self):
        self.doc.save(self.path)
