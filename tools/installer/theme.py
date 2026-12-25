"""Linen, stitched patches and artwork for the setup window."""
from PySide6.QtCore import QRectF, Qt
from PySide6.QtGui import QColor, QPainter, QPainterPath, QPen, QPixmap
from PySide6.QtWidgets import QFrame, QPushButton, QWidget

from target import ROOT

STYLE = """
QWidget { color: #344c41; font: 15px "Segoe UI", "Microsoft YaHei UI"; }
QLabel { background: transparent; }
QLabel#brand { font: bold 22px Georgia, "Microsoft YaHei UI"; }
QLabel#kicker { font: italic 25px Georgia, "Microsoft YaHei UI"; color: #526f5b; }
QLabel#title { font-size: 41px; font-weight: 700; color: #314c40; }
QLabel#edition { font: 14px Consolas; color: #496750; }
QLabel#hint { color: #5c7063; font-size: 13px; }
QLabel#command { font: 14px "DejaVu Sans Mono", Consolas; color: #523d42; background: #fffaf2;
    border: 1px solid #dfc4b7; border-radius: 8px; padding: 7px 10px; }
QLabel#field { font-weight: 600; font-size: 16px; }
QFrame#card { background: #fffdf6; border: 1px solid #dbd6c5; border-radius: 16px; }
QLineEdit,QPlainTextEdit { border: 1px solid #cfcbb9; background: #faf9f0; border-radius: 9px;
    padding: 9px 12px; selection-background-color: #ac516e; }
QLineEdit:focus { border: 1px solid #bc6483; }
QPlainTextEdit { font: 13px Consolas; }
QPushButton { background: transparent; border: 0; padding: 6px; color: #50685b; }
QPushButton:hover { color: #963a5a; }
QPushButton:focus { border: 1px dashed #a15470; border-radius: 9px; }
QPushButton#lang { padding: 6px 12px; border-radius: 10px; }
QPushButton#lang:checked { background: #f6dce3; color: #883a54; font-weight: 600; }
QProgressBar { background: #dce1d2; border: 0; border-radius: 5px; }
QProgressBar::chunk { background: #518f74; border-radius: 5px; }
"""


def stitch(p, rect, color, radius):
    pen = QPen(QColor(color), 1.3, Qt.PenStyle.DashLine, Qt.PenCapStyle.RoundCap)
    pen.setDashPattern([3, 4])
    p.setPen(pen)
    p.setBrush(Qt.BrushStyle.NoBrush)
    p.drawRoundedRect(rect, radius, radius)


class Linen(QWidget):
    def paintEvent(self, event):
        p = QPainter(self)
        p.fillRect(self.rect(), QColor("#f8f4e9"))
        p.setPen(QColor(152, 118, 76, 15))
        for x in range(0, self.width(), 7):
            p.drawLine(x, 0, x, self.height())
        for y in range(0, self.height(), 7):
            p.drawLine(0, y, self.width(), y)


class ButtonPatch(QWidget):
    def __init__(self, color, size):
        super().__init__()
        self.setFixedSize(size, size)
        self.color = QColor(color)

    def paintEvent(self, event):
        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        p.scale(self.width()/32, self.height()/32)
        p.setBrush(self.color)
        p.setPen(QPen(self.color.darker(124), 1.5))
        p.drawEllipse(1, 1, 30, 30)
        p.drawEllipse(5, 5, 22, 22)
        p.setPen(QPen(QColor("#fff8eb"), 2.6, Qt.PenStyle.SolidLine, Qt.PenCapStyle.RoundCap))
        p.drawLine(12, 12, 20, 20)
        p.drawLine(12, 20, 20, 12)


class Banner(QFrame):
    def __init__(self):
        super().__init__()
        self.art = QPixmap(str(ROOT / "assets/Kirbys_Epic_Yarn_Concept-Art.png"))
        self.setFixedHeight(202)

    def paintEvent(self, event):
        p = QPainter(self)
        p.setRenderHints(QPainter.RenderHint.Antialiasing | QPainter.RenderHint.SmoothPixmapTransform)
        rect = QRectF(self.rect()).adjusted(1, 1, -1, -4)
        shape = QPainterPath()
        shape.addRoundedRect(rect, 22, 22)
        p.fillPath(shape.translated(0, 3), QColor("#b3c9b6"))
        p.fillPath(shape, QColor("#dceee1"))
        p.setClipPath(shape)
        p.setPen(QPen(QColor(70, 110, 85, 15), 1.5))
        h = self.height()
        for i in range(-h, self.width()+h, 32):
            p.drawLine(i, 0, i+h, h)
            p.drawLine(i, h, i+h, 0)
        w = min(self.width() * .46, h * 1.83)
        p.drawPixmap(QRectF(self.width()-w-8, -14, w, w*565/800), self.art, QRectF(self.art.rect()))
        stitch(p, rect.adjusted(7, 7, -7, -7), "#91ad98", 16)


class FabricButton(QPushButton):
    def __init__(self, primary=False):
        super().__init__()
        self.primary = primary
        self.setFixedSize(194 if primary else 110, 54 if primary else 43)
        self.setCursor(Qt.CursorShape.PointingHandCursor)

    def paintEvent(self, event):
        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        fill, edge, thread, ink = (("#b64e73", "#923e5d", "#f6bacd", "#fff9ef") if self.primary else
                                   ("#f5efdf", "#cac2aa", "#c5bca7", "#3d5143"))
        if not self.isEnabled():
            fill, edge, thread, ink = "#eeeadf", "#d4d0c4", "#d1ccbf", "#787a73"
        elif self.isDown() or self.underMouse():
            fill = "#a24164" if self.primary else "#f6e1e5"
        r = QRectF(self.rect()).adjusted(1, 3 if self.isDown() else 1, -1, -5 if self.primary else -3)
        radius = 16 if self.primary else 10
        p.setPen(Qt.PenStyle.NoPen)
        p.setBrush(QColor(edge))
        p.drawRoundedRect(r.translated(0, 4 if self.primary else 2), radius, radius)
        p.setPen(QPen(QColor("#743653" if self.hasFocus() else edge), 2 if self.hasFocus() else 1))
        p.setBrush(QColor(fill))
        p.drawRoundedRect(r, radius, radius)
        stitch(p, r.adjusted(5, 5, -5, -5), thread, radius-4)
        font = self.font()
        font.setPixelSize(18 if self.primary else 15)
        font.setBold(self.primary)
        p.setFont(font)
        p.setPen(QColor(ink))
        p.drawText(r, Qt.AlignmentFlag.AlignCenter, self.text())
