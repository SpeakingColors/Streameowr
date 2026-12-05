#!/usr/bin/env python3
"""Builds the PDF manual from docs/MANUAL.md, with the pictures in docs/tour. usage: make_manual.py docs/MANUAL.md out.pdf"""
import sys, re, os
from reportlab.lib.pagesizes import A4
from reportlab.lib.styles import ParagraphStyle
from reportlab.lib import colors
from reportlab.lib.units import mm
from reportlab.platypus import SimpleDocTemplate, Paragraph, Spacer, Image, Table, TableStyle, PageBreak, ListFlowable, ListItem
src, out = sys.argv[1], sys.argv[2]; base = os.path.dirname(os.path.abspath(src))
ink = colors.HexColor('#17181d'); pink = colors.HexColor('#d4006a')
S = lambda n, **k: ParagraphStyle(n, fontName=k.pop('font', 'Helvetica'), textColor=k.pop('color', ink), **k)
H1 = S('h1', font='Helvetica-Bold', fontSize=24, leading=28, spaceAfter=6); H2 = S('h2', font='Helvetica-Bold', fontSize=15, leading=19, spaceBefore=12, spaceAfter=5, color=pink)
P = S('p', fontSize=10.5, leading=14.5, spaceAfter=5); B = S('b', fontSize=10.5, leading=14.5); C = S('c', fontSize=8.5, leading=11, color=colors.HexColor('#5a6072'), spaceAfter=8)
def inline(t):
    t = t.replace('&', '&amp;').replace('<', '&lt;').replace('>', '&gt;')
    t = re.sub(r'\*\*(.+?)\*\*', r'<b>\1</b>', t); t = re.sub(r'`(.+?)`', r'<font face="Courier">\1</font>', t); t = re.sub(r'\[(.+?)\]\((.+?)\)', r'\1', t)
    for a, b in (('►', '&gt;'), ('⏻', '(power)'), ('⋯', '...'), ('⧉', ''), ('→', '-&gt;')): t = t.replace(a, b)
    return t
story, lines, i = [], open(src, encoding='utf-8').read().split('\n'), 0
def pic(path, cap):
    f = os.path.join(base, path)
    if not os.path.exists(f): return
    from PIL import Image as PI
    w, h = PI.open(f).size; W = 174 * mm; story.append(Image(f, W, W * h / w)); story.append(Paragraph(inline(cap), C))
while i < len(lines):
    l = lines[i]
    if l.startswith('# '): story.append(Paragraph(inline(l[2:]), H1))
    elif l.startswith('## '): story.append(Paragraph(inline(l[3:]), H2))
    elif l.startswith('!['):
        m = re.match(r'!\[(.*?)\]\((.*?)\)', l); pic(m.group(2), m.group(1))
    elif l.startswith('|'):
        rows = []
        while i < len(lines) and lines[i].startswith('|'):
            c = [x.strip() for x in lines[i].strip('|').split('|')]
            if not all(set(x) <= set('-: ') for x in c): rows.append([Paragraph(inline(x), B) for x in c])
            i += 1
        t = Table(rows, colWidths=[42 * mm, 132 * mm]); t.setStyle(TableStyle([('GRID', (0, 0), (-1, -1), .4, colors.HexColor('#c3c7d1')), ('BACKGROUND', (0, 0), (-1, 0), colors.HexColor('#eef0f4')), ('VALIGN', (0, 0), (-1, -1), 'TOP')])); story.append(t); story.append(Spacer(1, 6)); continue
    elif re.match(r'^(\s*)([-*]|\d+\.) ', l):
        items = []
        while i < len(lines) and re.match(r'^(\s*)([-*]|\d+\.) ', lines[i]):
            items.append(ListItem(Paragraph(inline(re.sub(r'^(\s*)([-*]|\d+\.) ', '', lines[i])), B), leftIndent=14 + (10 if lines[i].startswith('  ') else 0))); i += 1
        story.append(ListFlowable(items, bulletType='bullet', start='•', leftIndent=12)); story.append(Spacer(1, 5)); continue
    elif l.strip() == '---': story.append(PageBreak())
    elif l.strip(): story.append(Paragraph(inline(l), P))
    i += 1
SimpleDocTemplate(out, pagesize=A4, leftMargin=18 * mm, rightMargin=18 * mm, topMargin=16 * mm, bottomMargin=16 * mm, title='Streameowr manual', author='Studio 87').build(story)
print('wrote', out)
