"""Bilingual launcher and installer."""
import os
from pathlib import Path
import sys
from tempfile import TemporaryDirectory
import traceback

from PySide6.QtCore import QStandardPaths, Qt, QThread, Signal
from PySide6.QtGui import QIcon
from PySide6.QtWidgets import (QApplication, QButtonGroup, QCheckBox, QFileDialog, QFrame, QHBoxLayout, QLabel,
                               QLineEdit, QPlainTextEdit, QPushButton, QVBoxLayout)

if not getattr(sys, "frozen", False):
    sys.path.insert(0, str(Path(__file__).resolve().parents[2] / "scripts"))
from target import BIN, CTR, RECOMP, ROOT, native
from desktop import shell
from pipeline import GAMES, Text, destination, setup
from notice import Notice
from theme import STYLE, Banner, ButtonPatch, FabricButton, Linen

READY = Text(*shell.READY)
ACTIONS = {
    "ready": Text("Install game", "安装游戏"),
    "busy": Text("Installing…", "正在安装…"),
    "failed": Text("Try again", "重试安装"),
    "done": Text("Play game", "启动游戏"),
}


def create_shortcut(out, desktop):
    if not desktop.is_absolute() or not desktop.is_dir():
        raise OSError(f"Desktop unavailable: {desktop}")
    exe = out / native.APP
    if not exe.is_file():
        raise FileNotFoundError(exe)
    return shell.shortcut(exe, desktop)


def label(name):
    widget = QLabel()
    widget.setTextFormat(Qt.TextFormat.PlainText)
    widget.setObjectName(name)
    return widget


def error_text(exc):
    if exc.args and isinstance(exc.args[0], Text):
        return exc.args[0]
    reason = str(exc) or type(exc).__name__
    return Text(f"Setup failed. {reason}", f"安装失败，请查看日志。{reason}")


class Worker(QThread):
    progress = Signal(int, object)
    line = Signal(str)

    def __init__(self, rom, out):
        super().__init__()
        self.rom, self.out = rom, out
        self.error = None

    def run(self):
        try:
            setup(self.rom, self.out, self.progress.emit, self.line.emit)
        except (Exception, SystemExit) as exc:
            self.error = error_text(exc)
            self.line.emit(traceback.format_exc())


class Window(Linen):
    def __init__(self):
        super().__init__()
        self.setWindowIcon(QIcon(str(ROOT / "src/app/KEY-3DS.ico")))
        self.setMinimumWidth(738)
        self.worker = None
        self.state = "ready"
        self.issue = native.tool_issue("module")
        self.message = READY
        layout = QVBoxLayout(self)
        layout.setContentsMargins(28, 12, 28, 14)
        layout.setSpacing(10)
        header = QHBoxLayout()
        header.setSpacing(10)
        header.addWidget(ButtonPatch("#ed9caf", 29))
        self.brand = label("brand")
        header.addWidget(self.brand, 1)
        self.languages = QButtonGroup(self)
        for i, name in enumerate(("English", "简体中文")):
            button = QPushButton(name)
            button.setObjectName("lang")
            button.setCheckable(True)
            button.setCursor(Qt.CursorShape.PointingHandCursor)
            self.languages.addButton(button, i)
            header.addWidget(button)
        self.languages.button(0).setChecked(True)
        self.languages.idClicked.connect(self.translate)
        layout.addLayout(header)
        self.banner = Banner()
        titles = QVBoxLayout(self.banner)
        titles.setContentsMargins(36, 12, 0, 12)
        titles.setSpacing(0)
        titles.addStretch()
        self.kicker = label("kicker")
        self.title = label("title")
        titles.addWidget(self.kicker)
        titles.addWidget(self.title)
        titles.addSpacing(13)
        edition = QHBoxLayout()
        edition.setSpacing(8)
        edition.addWidget(ButtonPatch("#89b397", 17))
        self.edition = label("edition")
        edition.addWidget(self.edition, 1)
        titles.addLayout(edition)
        titles.addStretch()
        layout.addWidget(self.banner)
        self.log = QPlainTextEdit()
        self.log.setReadOnly(True)
        self.log.setMinimumHeight(self.banner.height())
        self.log.hide()
        layout.addWidget(self.log, 1)
        card = QFrame()
        card.setObjectName("card")
        form = QVBoxLayout(card)
        form.setContentsMargins(22, 14, 22, 13)
        form.setSpacing(5)
        self.paths, self.buttons, self.labels = [], [], []
        for i in range(2):
            if i:
                form.addSpacing(5)
            caption = label("field")
            self.labels.append(caption)
            form.addWidget(caption)
            row = QHBoxLayout()
            row.setSpacing(10)
            field = QLineEdit()
            field.setFixedHeight(41)
            self.paths.append(field)
            row.addWidget(field, 1)
            button = FabricButton()
            button.clicked.connect(lambda checked=False, index=i: self.browse(index))
            self.buttons.append(button)
            row.addWidget(button)
            form.addLayout(row)
        self.paths[1].setText(str(GAMES))
        for field in self.paths:
            field.textChanged.connect(self.reset_action)
        self.hint = label("hint")
        self.hint.setWordWrap(True)
        options = QHBoxLayout()
        options.addWidget(self.hint, 1)
        self.shortcut = QCheckBox()
        self.shortcut.setChecked(True)
        options.addWidget(self.shortcut)
        form.addLayout(options)
        layout.addWidget(card)
        self.notice = Notice()
        layout.addWidget(self.notice)
        footer = QHBoxLayout()
        self.details = QPushButton()
        self.details.setCheckable(True)
        self.details.toggled.connect(self.toggle_log)
        footer.addWidget(self.details)
        self.copy = QPushButton()
        self.copy.clicked.connect(lambda: QApplication.clipboard().setText(self.log.toPlainText()))
        self.copy.hide()
        footer.addWidget(self.copy)
        self.folder = QPushButton()
        self.folder.clicked.connect(lambda: self.open_result(False))
        footer.addWidget(self.folder)
        footer.addStretch()
        self.action = FabricButton(primary=True)
        self.action.clicked.connect(self.start)
        footer.addWidget(self.action)
        layout.addLayout(footer)
        self.translate()
        self.resize(822, max(self.minimumHeight(), layout.totalHeightForWidth(822)))

    def t(self, en, zh):
        return zh if self.languages.checkedId() else en

    def translate(self):
        self.brand.setText(self.t("KEY-3DS Setup", "KEY-3DS 安装器"))
        self.setWindowTitle(self.brand.text())
        self.kicker.setText(self.t("Kirby’s", "星之卡比"))
        self.title.setText(self.t("Extra Epic Yarn", "毛线卡比 Plus"))
        self.edition.setText(self.t("BE4E   /   USA   /   ", "BE4E   /   美版   /   ") + native.LABEL)
        self.labels[0].setText(self.t("Cartridge image", "卡带镜像"))
        self.labels[1].setText(self.t("Install location", "游戏输出目录"))
        self.shortcut.setText(self.t("Create desktop shortcut", "创建桌面快捷方式"))
        self.paths[0].setPlaceholderText(self.t("Choose a decrypted US .cci or .3ds file", "选择已解密的美版 .cci 或 .3ds 文件"))
        self.paths[1].setPlaceholderText(self.t("Choose a game folder", "选择游戏目录"))
        for field, button, caption in zip(self.paths, self.buttons, self.labels):
            field.setAccessibleName(caption.text())
            button.setText(self.t("Browse…", "浏览…"))
            button.setAccessibleName(button.text() + " " + caption.text())
        self.copy.setText(self.t("Copy log", "复制日志"))
        self.folder.setText(self.t("Open folder", "打开游戏目录"))
        self.toggle_log(self.details.isChecked())
        self.refresh()

    def refresh(self):
        self.hint.setText(self.t("Choose an empty folder or an existing KEY-3DS installation.",
                                 "请选择空目录或已有的 KEY-3DS 安装目录。"))
        if Path(self.paths[1].text().strip().strip('"')) == GAMES and not (GAMES / native.APP).is_file():
            self.hint.setText(self.t("Game folder   ", "游戏目录   ") + str(GAMES / "KEY-3DS"))
        self.action.setText(self.t("Check again", "重新检测") if self.issue else self.t(*ACTIONS[self.state]))
        self.shortcut.setEnabled(self.state in ("ready", "failed"))
        self.folder.setVisible(self.state == "done")
        self.notice.refresh(self.t, self.state, self.message, self.issue)

    def toggle_log(self, visible):
        self.banner.setVisible(not visible)
        self.log.setVisible(visible)
        self.copy.setVisible(visible)
        self.details.setText(self.t("−  Hide log", "－  收起日志") if visible else self.t("+  Installation log", "＋  安装日志"))

    def browse(self, index):
        if index:
            path = QFileDialog.getExistingDirectory(self, self.labels[1].text(), self.paths[1].text())
        else:
            path = QFileDialog.getOpenFileName(self, self.labels[0].text(), "",
                                                self.t("Cartridge", "卡带镜像") + " (*.cci *.3ds)")[0]
        if path:
            self.paths[index].setText(str(Path(path)))

    def reset_action(self):
        self.state = "ready"
        self.update_progress(0, READY)

    def update_progress(self, value, message):
        self.message = message
        self.notice.bar.setValue(value)
        self.refresh()

    def open_result(self, play):
        out = self.worker.out
        try:
            shell.open_result(out, play)
        except OSError as exc:
            self.notice.status.setText(self.t("Could not open game folder or application. ", "无法打开游戏目录或程序。") + str(exc))

    def start(self):
        if self.state == "done":
            self.open_result(True)
            return
        self.log.clear()
        if self.issue:
            self.issue = native.tool_issue("module")
            self.state = "failed" if self.issue else "ready"
            self.update_progress(0, READY)
            return
        values = [x.text().strip().strip('"') for x in self.paths]
        if not all(values):
            self.message = Text("Select a cartridge and an install location.", "请填写卡带镜像和游戏输出目录。")
            self.refresh()
            return
        try:
            rom, folder = [Path(x).expanduser().resolve() for x in values]
            out = destination(folder)
        except (RuntimeError, OSError, ValueError) as exc:
            self.state = "failed"
            self.message = error_text(exc)
            self.log.appendPlainText(traceback.format_exc())
            self.details.setChecked(True)
            self.refresh()
            return
        self.log.appendPlainText(f"ROM: {rom}\nOutput: {out}")
        for item in [*self.paths, *self.buttons, self.action]:
            item.setEnabled(False)
        self.state = "busy"
        self.refresh()
        self.worker = Worker(rom, out)
        self.worker.progress.connect(self.update_progress)
        self.worker.line.connect(self.log.appendPlainText)
        self.worker.finished.connect(self.finish)
        self.worker.start()

    def finish(self):
        for item in [*self.paths, *self.buttons, self.action]:
            item.setEnabled(True)
        if self.worker.error:
            self.state = "failed"
            self.message = self.worker.error
            self.details.setChecked(True)
        else:
            self.state = "done"
            if self.shortcut.isChecked():
                try:
                    desktop = QStandardPaths.writableLocation(QStandardPaths.StandardLocation.DesktopLocation)
                    link = create_shortcut(self.worker.out, Path(desktop))
                    self.log.appendPlainText(f"Desktop shortcut: {link}")
                except OSError:
                    self.message = Text("Game installed, but the desktop shortcut could not be created. See the log.",
                                        "游戏已安装，但桌面快捷方式创建失败。请查看日志。")
                    self.log.appendPlainText(traceback.format_exc())
                    self.details.setChecked(True)
        self.refresh()

    def closeEvent(self, event):
        if self.state == "busy":
            self.notice.status.setText(self.t("Wait for setup to finish before closing.", "请等待本次安装结束后再关闭。"))
            event.ignore()


def self_test(window, log):
    def check(name, actual, expected):
        log(f"{name}: {actual!r}")
        if actual != expected:
            raise AssertionError(f"{name}: expected {expected!r}, got {actual!r}")

    if window.issue:
        check("Missing tools prompt", window.notice.command.text(), window.issue[1])
    for tool in (CTR, RECOMP):
        check(f"{tool.name} executable", os.access(tool, os.X_OK), True)
    window.ensurePolished()
    window.layout().activate()
    check("Window rendered", not window.grab().isNull(), True)
    check("Banner loaded", not window.banner.art.isNull(), True)
    check("Default folder", window.paths[1].text(), str(GAMES))
    check("Default language", window.languages.checkedId(), 0)
    check("Shortcut enabled", window.shortcut.isChecked(), True)
    window.shortcut.click()
    window.languages.button(1).click()
    if window.issue:
        check("Chinese missing tools prompt", window.notice.status.text().startswith("需要安装编译工具"), True)
    check("Shortcut choice preserved", window.shortcut.isChecked(), False)
    check("Chinese shortcut label", window.shortcut.text(), "创建桌面快捷方式")
    check("Chinese install label", window.action.text(), "重新检测" if window.issue else "安装游戏")

    with TemporaryDirectory() as temp:
        out = BIN
        expected = out / native.APP
        log(f"Creating shortcut for {expected}")
        link = create_shortcut(out, Path(temp))
        shell.verify_shortcut(link, expected)


def main():
    testing = sys.argv[1:] == ["--self-test"]

    def log(message):
        # The windowed PyInstaller executable has no stdout or stderr.
        if testing and os.environ.get("KEY3DS_SELF_TEST_LOG"):
            with Path(os.environ["KEY3DS_SELF_TEST_LOG"]).open("a", encoding="utf-8") as report:
                print(message, file=report)
        elif sys.stderr:
            print(message, file=sys.stderr)

    try:
        if testing:
            log(f"Initializing Qt with Python {sys.version}")
        app = QApplication(sys.argv)
        app.setStyle("Fusion")
        app.setStyleSheet(STYLE)
        window = Window()
        if testing:
            self_test(window, log)
            return 0
        window.show()
        return app.exec()
    except Exception:
        if not testing:
            raise
        log(traceback.format_exc())
        return 1


if __name__ == "__main__":
    sys.exit(main())
