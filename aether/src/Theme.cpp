#include "Theme.h"

#include <QApplication>
#include <QColor>
#include <QString>
#include <QFont>
#include <QIcon>
#include <QPainter>
#include <QPalette>
#include <QPixmap>
#include <QRadialGradient>

namespace aether {
namespace {

QString styleSheet()
{
    return QString::fromLatin1(R"(
QMainWindow, QWidget#central { background: #0c1018; color: #d7e0ec; }
QWidget#side { background: #121826; }
QLabel { color: #d7e0ec; background: transparent; }
QLabel#kicker { color: #5ad0ff; font-size: 11px; font-weight: 600; }
QLabel#title { color: #f4f7fb; font-size: 28px; font-weight: 600; }
QLabel#subtitle { color: #8ea0b8; font-size: 12px; }
QLabel#section { color: #9fb0c6; font-size: 11px; font-weight: 600; padding-top: 2px; }
QLabel#statKey, QLabel#hint { color: #8ea0b8; }
QLabel#statVal { color: #eef3f8; }
QLabel#blurb { color: #a9b7c9; font-size: 12px; }
QLabel#badgeOk { color: #8ee0b0; padding-right: 10px; }
QLabel#badgeBad { color: #ff8d7a; padding-right: 10px; }
QFrame#accent {
    background: qlineargradient(x1:0, y1:0, x2:1, y2:0,
        stop:0 #ffb15a, stop:0.48 #5ad0ff, stop:1 #8a7dff);
    border: none;
    min-height: 3px;
    max-height: 3px;
}
QPushButton {
    background: #1a2436;
    border: 1px solid #31425c;
    border-radius: 6px;
    padding: 6px 8px;
    color: #e6edf7;
    min-height: 26px;
}
QPushButton:hover { background: #24344c; border-color: #3d5d80; }
QPushButton:pressed { background: #162033; }
QPushButton:checked { background: #1a4560; border-color: #5ad0ff; color: #f3fbff; }
QComboBox {
    background: #1a2436;
    border: 1px solid #31425c;
    border-radius: 6px;
    padding: 5px 8px;
    color: #e6edf7;
    min-height: 22px;
}
QComboBox:hover { border-color: #3d5d80; }
QComboBox::drop-down { border: none; width: 22px; }
QComboBox QAbstractItemView {
    background: #1a2436;
    color: #e6edf7;
    selection-background-color: #1e4d6e;
    outline: 0;
    border: 1px solid #31425c;
}
QSlider::groove:horizontal { height: 4px; background: #243044; border-radius: 2px; }
QSlider::sub-page:horizontal { background: #1e6f93; border-radius: 2px; }
QSlider::handle:horizontal {
    width: 14px; height: 14px; margin: -6px 0; border-radius: 7px;
    background: #d7e6f4; border: 2px solid #5ad0ff;
}
QCheckBox { spacing: 8px; color: #d5dde8; background: transparent; }
QCheckBox::indicator {
    width: 16px; height: 16px; border: 1px solid #3d5270;
    border-radius: 4px; background: #0f1522;
}
QCheckBox::indicator:checked { background: #1e6f93; border-color: #5ad0ff; }
QScrollArea { border: none; background: #121826; }
QScrollBar:vertical { background: #121826; width: 10px; margin: 0; }
QScrollBar::handle:vertical { background: #31425c; border-radius: 4px; min-height: 24px; }
QScrollBar::add-line:vertical, QScrollBar::sub-line:vertical { height: 0; }
QScrollBar::add-page:vertical, QScrollBar::sub-page:vertical { background: none; }
QStatusBar { background: #0c1018; color: #8ea0b8; border-top: 1px solid #243044; }
QToolTip { background: #1a2436; color: #e6edf7; border: 1px solid #31425c; padding: 4px 6px; }
)");
}

}

void applyTheme(QApplication& app)
{
    app.setStyle("Fusion");
    QPalette pal = app.palette();
    pal.setColor(QPalette::Window, QColor(12, 16, 24));
    pal.setColor(QPalette::WindowText, QColor(215, 224, 236));
    pal.setColor(QPalette::Base, QColor(18, 24, 38));
    pal.setColor(QPalette::AlternateBase, QColor(26, 36, 54));
    pal.setColor(QPalette::Text, QColor(230, 237, 247));
    pal.setColor(QPalette::Button, QColor(26, 36, 54));
    pal.setColor(QPalette::ButtonText, QColor(230, 237, 247));
    pal.setColor(QPalette::Highlight, QColor(30, 77, 110));
    pal.setColor(QPalette::HighlightedText, QColor(255, 255, 255));
    pal.setColor(QPalette::ToolTipBase, QColor(26, 36, 54));
    pal.setColor(QPalette::ToolTipText, QColor(230, 237, 247));
    app.setPalette(pal);
    app.setStyleSheet(styleSheet());

    QFont font("Microsoft YaHei");
    font.setPointSize(10);
    app.setFont(font);
    app.setWindowIcon(appIcon());
}

QIcon appIcon()
{
    QPixmap pm(64, 64);
    pm.fill(Qt::transparent);
    QPainter painter(&pm);
    painter.setRenderHint(QPainter::Antialiasing, true);
    QRadialGradient disk(32, 32, 30);
    disk.setColorAt(0.0, QColor(36, 52, 78));
    disk.setColorAt(1.0, QColor(8, 12, 20));
    painter.setPen(Qt::NoPen);
    painter.setBrush(disk);
    painter.drawEllipse(2, 2, 60, 60);

    auto glow = [&painter](double x, double y, double radius, const QColor& color) {
        QRadialGradient gradient(x, y, radius);
        QColor mid = color;
        mid.setAlpha(220);
        QColor edge = color;
        edge.setAlpha(0);
        gradient.setColorAt(0.0, mid);
        gradient.setColorAt(1.0, edge);
        painter.setBrush(gradient);
        painter.drawEllipse(QPointF(x, y), radius, radius);
        painter.setBrush(QColor(255, 255, 255, 230));
        painter.drawEllipse(QPointF(x, y), radius * 0.28, radius * 0.28);
    };
    glow(26, 36, 16, QColor(255, 176, 96));
    glow(44, 26, 10, QColor(120, 206, 255));
    glow(42, 44, 6, QColor(186, 164, 255));
    painter.end();
    return QIcon(pm);
}

}
