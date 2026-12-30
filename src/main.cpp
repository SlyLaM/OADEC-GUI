#include "window.h"
#include <QApplication>
#include <QFont>
#include <QPalette>
#include <QStyleFactory>
#include <QTimer>
int main(int argc,char** argv) {
    QApplication app(argc,argv);
    app.setApplicationName("OADEC GUI");
    app.setOrganizationName("SlyLaM");
    app.setApplicationVersion(QStringLiteral(OADEC_GUI_VERSION));
    app.setStyle(QStyleFactory::create("Fusion"));
    QPalette p;
    p.setColor(QPalette::Window,QColor("#1c2026"));
    p.setColor(QPalette::WindowText,QColor("#e1e7ee"));
    p.setColor(QPalette::Base,QColor("#222831"));
    p.setColor(QPalette::AlternateBase,QColor("#29313b"));
    p.setColor(QPalette::Text,QColor("#e1e7ee"));
    p.setColor(QPalette::Button,QColor("#303944"));
    p.setColor(QPalette::ButtonText,QColor("#e1e7ee"));
    p.setColor(QPalette::Highlight,QColor("#218aa3"));
    p.setColor(QPalette::HighlightedText,Qt::white);
    app.setPalette(p);
    app.setStyleSheet(R"(
      QWidget { font-size: 12px; }
      QGroupBox { border:1px solid #38424e; border-radius:7px; margin-top:16px; padding:10px 8px 6px; font-weight:600; }
      QGroupBox::title { subcontrol-origin:margin; left:10px; padding:0 4px; color:#b9c9d4; }
      QPushButton { border:1px solid #475362; border-radius:5px; padding:7px 12px; background:#303944; }
      QPushButton:hover { background:#3d4b58; }
      QPushButton:disabled { color:#72808d; background:#252a30; border-color:#343b43; }
      QPushButton#decode { background:#147d95; color:white; font-weight:700; border:1px solid #299bb1; }
      QPushButton#decode:hover { background:#1994ac; }
      QPushButton#decode:disabled { background:#27343a; color:#72808d; border-color:#39454c; }
      QLineEdit,QComboBox,QPlainTextEdit,QTableWidget { border:1px solid #3a4653; border-radius:4px; background:#222831; padding:4px; }
      QComboBox::drop-down { border:0; width:18px; }
      QHeaderView::section { background:#2b333d; color:#b9c9d4; padding:7px; border:0; border-right:1px solid #3a4653; }
      QProgressBar { border:1px solid #42515c; border-radius:4px; background:#222831; text-align:center; min-height:17px; }
      QProgressBar::chunk { background:#2598ad; border-radius:3px; }
    )");
    Window window;
    if(app.arguments().contains("--verify-bundled-tools")) return window.verifyBundledTools()?0:1;
    const bool smoke=app.arguments().contains("--smoke-test");
    if(smoke && !window.verifyOutputMode()) return 2;
    window.show();
    if(smoke) QTimer::singleShot(300,&app,&QApplication::quit);
    return app.exec();
}
