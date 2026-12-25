"""Stitched status strip and copyable build prerequisites."""
from PySide6.QtCore import QPointF, QRectF, Qt, QTimer
from PySide6.QtGui import QColor, QPainter, QPainterPath, QPen
from PySide6.QtWidgets import (QApplication, QFrame, QHBoxLayout, QLabel, QProgressBar,
                               QVBoxLayout, QWidget)

from theme import FabricButton, stitch


class YarnBall(QWidget):
    def __init__(self):
        super().__init__()
        self.setFixedSize(64, 62)

    def paintEvent(self, event):
        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        p.setPen(Qt.PenStyle.NoPen)
        p.setBrush(QColor(100, 48, 43, 30))
        p.drawEllipse(QRectF(6, 49, 46, 9))
        for x, y in [(34, 4), (50, 10)]:
            p.setPen(QPen(QColor("#aa7049"), 3, Qt.PenStyle.SolidLine, Qt.PenCapStyle.RoundCap))
            p.drawLine(x, y, 19, 39)
            p.setBrush(QColor("#ffca71"))
            p.setPen(QPen(QColor("#a96b41"), 1.4))
            p.drawEllipse(QPointF(x, y), 3.1, 3.1)
        thread = QPainterPath(QPointF(32, 48))
        thread.cubicTo(58, 64, 48, 31, 62, 47)
        p.setBrush(Qt.BrushStyle.NoBrush)
        p.setPen(QPen(QColor("#b9476c"), 3, Qt.PenStyle.SolidLine, Qt.PenCapStyle.RoundCap))
        p.drawPath(thread)
        ball = QPainterPath()
        ball.addEllipse(QRectF(5, 14, 41, 41))
        p.fillPath(ball, QColor("#d9658b"))
        p.setClipPath(ball)
        for color, width, dy in [("#a94366", 2, 2), ("#ffabc2", 1.6, 0)]:
            p.setPen(QPen(QColor(color), width))
            for i in range(5):
                strand = QPainterPath(QPointF(1, 35 + i*5 + dy))
                strand.quadTo(14, 26 + i*5 + dy, 43, 14 + i*4 + dy)
                p.drawPath(strand)
                strand = QPainterPath(QPointF(10 + i*5, 8 + dy))
                strand.quadTo(9 + i*4, 18 + dy, 17 + i*4, 26 - i*2 + dy)
                p.drawPath(strand)
                strand = QPainterPath(QPointF(21 + i*5, 46 - i*2 + dy))
                strand.quadTo(28 + i*4, 50 - i*2 + dy, 30 + i*6, 60 + dy)
                p.drawPath(strand)
        p.setClipping(False)
        p.setPen(QPen(QColor("#ac4267"), 1.5))
        p.drawPath(ball)


class Notice(QFrame):
    def __init__(self):
        super().__init__()
        self.alert = False
        layout = QHBoxLayout(self)
        layout.setContentsMargins(14, 12, 19, 14)
        layout.setSpacing(12)
        layout.addWidget(YarnBall())
        body = QVBoxLayout()
        body.setSpacing(7)
        body.setAlignment(Qt.AlignmentFlag.AlignVCenter)
        layout.addLayout(body, 1)
        heading = QHBoxLayout()
        self.status = QLabel()
        self.status.setTextFormat(Qt.TextFormat.PlainText)
        self.status.setWordWrap(True)
        self.status.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse)
        heading.addWidget(self.status, 1)
        self.percent = QLabel()
        self.percent.setObjectName("field")
        heading.addWidget(self.percent)
        body.addLayout(heading)
        self.bar = QProgressBar()
        self.bar.setTextVisible(False)
        self.bar.setFixedHeight(10)
        self.bar.setValue(0)
        body.addWidget(self.bar)
        self.tip = QLabel()
        self.tip.setObjectName("hint")
        self.tip.setWordWrap(True)
        body.addWidget(self.tip)
        row = QHBoxLayout()
        self.command = QLabel()
        self.command.setObjectName("command")
        self.command.setTextFormat(Qt.TextFormat.PlainText)
        self.command.setTextInteractionFlags(Qt.TextInteractionFlag.TextSelectableByMouse)
        self.command.setWordWrap(True)
        row.addWidget(self.command, 1)
        self.copy = FabricButton()
        self.copy.setFixedWidth(140)
        self.copy.clicked.connect(self.copy_command)
        row.addWidget(self.copy)
        body.addLayout(row)
        self.feedback = QTimer(self, singleShot=True, interval=1600)
        self.feedback.timeout.connect(lambda: self.copy.setText(self.copy_label))

    def copy_command(self):
        QApplication.clipboard().setText(self.command.text())
        self.copy.setText(self.copied_label)
        self.feedback.start()

    def refresh(self, t, state, message, issue):
        self.alert = bool(issue) or state == "failed"
        self.status.setStyleSheet("color: #8c3452; font-weight: bold" if self.alert else "")
        self.percent.setText(f"{self.bar.value()}%")
        self.tip.setVisible(bool(issue))
        command = issue[1] if issue else ""
        self.command.setVisible(bool(command))
        self.copy.setVisible(bool(command))
        self.setMinimumHeight(134 if command else 0)
        self.percent.setVisible(not issue)
        self.bar.setVisible(not issue)
        if issue:
            title = t("Still missing", "仍需安装") if state == "failed" else t("Build tools required", "需要安装编译工具")
            self.status.setText(title + "  ·  " + issue[0])
            hint = t("On Debian or Ubuntu, run this command in a terminal and select Check again.",
                     "在 Debian / Ubuntu 终端中运行下方命令，完成后点击“重新检测”。")
            self.tip.setText(hint if command else t("Update the tool above, then check again.", "请更新以上工具后重新检测。"))
            self.command.setText(command)
            self.copy_label = t("Copy", "复制命令")
            self.copied_label = t("Copied!", "已复制")
            self.copy.setText(self.copy_label)
        else:
            self.status.setText(t(*message))
        self.update()

    def paintEvent(self, event):
        p = QPainter(self)
        p.setRenderHint(QPainter.RenderHint.Antialiasing)
        r = QRectF(self.rect()).adjusted(1, 1, -1, -4)
        edge, fill, yarn = (("#deb7ac", "#fce8df", "#d69586") if self.alert else
                            ("#b7ceba", "#e4f1e6", "#98b69f"))
        p.setPen(Qt.PenStyle.NoPen)
        p.setBrush(QColor(edge))
        p.drawRoundedRect(r.translated(0, 3), 16, 16)
        p.setBrush(QColor(fill))
        p.setPen(QPen(QColor(edge), 1))
        p.drawRoundedRect(r, 16, 16)
        stitch(p, r.adjusted(6, 6, -6, -6), yarn, 11)
