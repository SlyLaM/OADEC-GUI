#include "window.h"
#include <QtWidgets>
#include <QDesktopServices>
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QCloseEvent>
#include <QJsonDocument>
#include <QJsonArray>
#include <QJsonObject>
#include <QStandardPaths>
#include <QKeyEvent>
#include <QShortcut>
#include <QPersistentModelIndex>
#include <algorithm>
#include <exception>
#include <functional>
#include <initializer_list>
#include <utility>

namespace {
constexpr int CodecRole=Qt::UserRole+1, DurationRole=Qt::UserRole+2;
std::string utf8(const QString& s) { return s.toUtf8().toStdString(); }
QStringList strings(const oa::Args& args) {
    QStringList out;
    for(const auto& s:args) out << QString::fromUtf8(s.data(),qsizetype(s.size()));
    return out;
}
QString rawCodec(const QString& path) {
    const auto ext=QFileInfo(path).suffix().toLower();
    if(ext=="thd" || ext=="truehd") return "truehd";
    if(ext=="ec3" || ext=="eac3") return "eac3";
    if(ext=="ac3" || ext=="mlp") return ext;
    return {};
}
double number(const QJsonValue& v) { return v.isString()?v.toString().toDouble():v.toDouble(); }
void writeText(const QString& p,const QByteArray& data) {
    QSaveFile f(p);
    if(f.open(QIODevice::WriteOnly) && f.write(data)==data.size()) f.commit();
}
QLabel* label(const QString& s) {
    auto* l=new QLabel(s); l->setStyleSheet("color:#9faeba;"); return l;
}
QString exportStem(const QString& input) {
    const auto stem=QFileInfo(input).completeBaseName();
    return stem.isEmpty()?QStringLiteral("source"):stem;
}
QString exportTarget(const QDir& dir,const QString& input,const oa::Options& options) {
    auto name=exportStem(input);
    if(options.mode==oa::Mode::Render||options.mode==oa::Mode::Channels)
        name+="."+QString::fromStdString(options.container);
    // ADM and DAMF take the complete base (including internal dots) and add their own suffixes.
    return dir.filePath(name);
}
bool hasExportedAudio(const QDir& dir,const QString& input,const oa::Options& options) {
    const auto stem=exportStem(input);
    auto hasFile=[&](const QString& name,qint64 minimum=1){
        const QFileInfo info(dir.filePath(name));return info.isFile()&&info.size()>=minimum;
    };
    if(options.mode==oa::Mode::Adm)return hasFile(stem+".wav",45);
    if(options.mode==oa::Mode::Damf)return hasFile(stem+".atmos")&&hasFile(stem+".atmos.audio")&&hasFile(stem+".atmos.metadata");
    const auto suffix="."+QString::fromStdString(options.container);
    if(!options.mono)return hasFile(stem+suffix);
    // Compare actual names instead of interpreting source characters like '[' as a glob.
    for(const auto& file:dir.entryInfoList(QDir::Files)){
        const auto name=file.fileName();
        if(name.startsWith(stem+".")&&name.endsWith(suffix)&&name!=stem+suffix&&file.size()>0)return true;
    }
    return false;
}
QTableWidgetItem* cell(const QString& s) {
    auto* i=new QTableWidgetItem(s); i->setFlags(i->flags() & ~Qt::ItemIsEditable); return i;
}
enum QueueColumn { SourceColumn, RemoveColumn, StreamColumn, StatusColumn, QueueColumnCount };
class SourceQueue final : public QTableWidget {
public:
    explicit SourceQueue(std::function<void()> changed):QTableWidget(0,QueueColumnCount),changed(std::move(changed)) {
        setHorizontalHeaderLabels({"Source","","Audio stream","Status"});
        horizontalHeader()->setSectionResizeMode(SourceColumn,QHeaderView::Stretch);
        horizontalHeader()->setSectionResizeMode(RemoveColumn,QHeaderView::Fixed);
        horizontalHeader()->resizeSection(RemoveColumn,34);
        horizontalHeader()->setSectionResizeMode(StreamColumn,QHeaderView::Stretch);
        horizontalHeader()->setSectionResizeMode(StatusColumn,QHeaderView::ResizeToContents);
        verticalHeader()->hide();
        setSelectionBehavior(QAbstractItemView::SelectRows);
        setSelectionMode(QAbstractItemView::ExtendedSelection);
        setAlternatingRowColors(true);setEditTriggers(QAbstractItemView::NoEditTriggers);
        setMinimumHeight(160);
        for(auto key:{Qt::Key_Backspace,Qt::Key_Delete}){
            auto* shortcut=new QShortcut(QKeySequence(key),this);
            shortcut->setContext(Qt::WidgetWithChildrenShortcut);
            shortcut->setAutoRepeat(false);
            connect(shortcut,&QShortcut::activated,this,[this]{
                if(!QApplication::activePopupWidget())removeSelection();
            });
        }
    }
    int appendSource(const QFileInfo& file){
        const int r=rowCount();insertRow(r);setRowHeight(r,36);
        auto* f=cell(file.fileName());f->setData(Qt::UserRole,file.absoluteFilePath());f->setToolTip(file.absoluteFilePath());setItem(r,SourceColumn,f);
        auto* combo=new QComboBox;setCellWidget(r,StreamColumn,combo);setItem(r,StatusColumn,cell("Pending"));
        auto* holder=new QWidget;auto* box=new QHBoxLayout(holder);box->setContentsMargins(0,0,0,0);
        auto* cross=new QToolButton;cross->setText("×");cross->setObjectName("removeSource");
        cross->setToolTip("Remove this file from the queue");cross->setAccessibleName("Remove "+file.fileName());
        cross->setFocusPolicy(Qt::NoFocus);cross->setFixedSize(26,26);cross->setAutoRaise(true);
        cross->setStyleSheet("QToolButton { color:#9faeba; font-size:20px; border:0; } QToolButton:hover { color:#ffc0c0; background:#343b43; border-radius:4px; } QToolButton:disabled { color:#55616b; }");
        box->addWidget(cross,0,Qt::AlignCenter);setCellWidget(r,RemoveColumn,holder);
        // Persistent indices track surviving files when preceding rows are removed.
        const QPersistentModelIndex index(model()->index(r,SourceColumn));
        connect(cross,&QToolButton::clicked,this,[this,index]{
            if(!isEnabled()||!index.isValid())return;
            removeRow(index.row());changed();
        });
        return r;
    }
    void removeSelection(){
        if(!isEnabled())return; // row indices must stay stable during probing/decoding
        QList<int> rows;
        for(const auto& index:selectionModel()->selectedRows(SourceColumn))rows.append(index.row());
        if(rows.isEmpty())return;
        std::sort(rows.begin(),rows.end(),std::greater<int>());
        for(int r:rows)removeRow(r);
        changed();
    }
protected:
    void keyPressEvent(QKeyEvent* event) override {
        if(event->modifiers()==Qt::NoModifier&&(event->key()==Qt::Key_Backspace||event->key()==Qt::Key_Delete)){
            if(!event->isAutoRepeat()&&!QApplication::activePopupWidget())removeSelection();
            event->accept();return;
        }
        QTableWidget::keyPressEvent(event);
    }
private:
    std::function<void()> changed;
};
}
Window::Window(QWidget* parent):QMainWindow(parent) {
    setWindowTitle(QStringLiteral("OADEC GUI  •  %1").arg(QCoreApplication::applicationVersion()));
    setMinimumSize(860,650); resize(1080,820); setAcceptDrops(true);
    auto* central=new QWidget; setCentralWidget(central);
    auto* outer=new QVBoxLayout(central); outer->setContentsMargins(20,16,20,16); outer->setSpacing(10);
    auto* heading=new QHBoxLayout;
    auto* name=new QLabel("OADEC"); name->setStyleSheet("font-size:29px;font-weight:700;color:#e9f3f6;");
    heading->addWidget(name);
    auto* desc=label("OBJECT AUDIO DECODER"); desc->setStyleSheet("color:#57b9d1; font-weight:600;"); heading->addWidget(desc);
    heading->addStretch(); toolsButton=new QPushButton("Tools / Settings"); heading->addWidget(toolsButton);
    outer->addLayout(heading);
    // Keep the header accessible while the body scrolls on short/high-DPI displays.
    // The content advertises its real minimum height instead of crushing controls.
    auto* scroll=new QScrollArea;
    scroll->setObjectName("contentScroll");
    scroll->setFrameShape(QFrame::NoFrame);
    scroll->setWidgetResizable(true);
    auto* content=new QWidget;
    auto* root=new QVBoxLayout(content); root->setContentsMargins(0,0,0,0); root->setSpacing(10);
    root->setSizeConstraint(QLayout::SetMinimumSize);
    scroll->setWidget(content);
    outer->addWidget(scroll,1);
    settingsPanel=new QGroupBox("External tools"); auto* settings=new QGridLayout(settingsPanel);
    settingsPanel->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
    engine=new QLineEdit; ffmpeg=new QLineEdit; ffprobe=new QLineEdit;
    QSettings saved;
    engine->setText(saved.value("engine").toString()); ffmpeg->setText(saved.value("ffmpeg").toString()); ffprobe->setText(saved.value("ffprobe").toString());
    const QStringList names={"oadec","ffmpeg","ffprobe"};
    const QList<QLineEdit*> fields={engine,ffmpeg,ffprobe};
    for(int i=0;i<3;i++) {
        settings->addWidget(label(names[i]),i,0); fields[i]->setPlaceholderText("Use bundled tool (or PATH fallback)");
        settings->addWidget(fields[i],i,1); auto* b=new QPushButton("Browse…"); settings->addWidget(b,i,2);
        connect(b,&QPushButton::clicked,this,[this,f=fields[i]]{chooseTool(f);});
    }
    root->addWidget(settingsPanel); settingsPanel->hide();
    connect(toolsButton,&QPushButton::clicked,this,[this,scroll]{
        const bool opening=settingsPanel->isHidden();
        settingsPanel->setVisible(opening);
        if(opening)scroll->verticalScrollBar()->setValue(0);
    });

    auto* sourceGroup=new QGroupBox("Source queue"); auto* sourceBox=new QVBoxLayout(sourceGroup);
    auto* toolbar=new QHBoxLayout; add=new QPushButton("+ Add files…"); remove=new QPushButton("Remove selected");
    toolbar->addWidget(add); toolbar->addWidget(remove); toolbar->addStretch(); toolbar->addWidget(label("Drop audio or video files here"));
    sourceBox->addLayout(toolbar);
    auto* queue=new SourceQueue([this]{setBusy(false);});table=queue;sourceBox->addWidget(table);
    detail=label("Choose a stream per file. Atmos is confirmed by oadec before export.");
    detail->setWordWrap(true); sourceBox->addWidget(detail); root->addWidget(sourceGroup,2);
    connect(add,&QPushButton::clicked,this,[this]{
        addFiles(QFileDialog::getOpenFileNames(this,"Add audio / video",{}, "Media (*.thd *.truehd *.ec3 *.eac3 *.ac3 *.mlp *.mkv *.mka *.mp4 *.m4a *.mov *.m2ts *.ts *.avi);;All files (*)"));
    });
    connect(remove,&QPushButton::clicked,queue,&SourceQueue::removeSelection);

    auto* formatGroup=new QGroupBox("Export configuration"); auto* config=new QGridLayout(formatGroup);
    mode=new QComboBox;
    mode->addItems({"ADM BWF — object master","DAMF — Dolby Atmos file set","PCM — render to speakers","PCM — decode channel presentation"});
    layout=new QComboBox; layout->addItems({"2.0","5.1","5.1.2","5.1.4","7.1","7.1.2","7.1.4","9.1.6"}); layout->setCurrentText("7.1.4");
    sample=new QComboBox; sample->addItem("24-bit integer","s24"); sample->addItem("32-bit float","f32"); sample->addItem("32-bit integer","s32");
    presentation=new QComboBox; presentation->addItem("2 — usually 7.1","2");presentation->addItem("1 — usually 5.1","1");presentation->addItem("0 — usually stereo","0");presentation->addItem("3 — spatial elements (TrueHD)","3");
    container=new QComboBox;container->addItem("WAV / RF64","wav");container->addItem("Wave64","w64");container->addItem("Core Audio CAF","caf");
    fps=new QComboBox;fps->addItems({"24","25","30"});fps->setCurrentText("25");
    // QSS padding must fit even when the fields are disabled or space is tight.
    for(auto* combo:{mode,layout,sample,presentation,container,fps}){
        combo->setSizePolicy(combo->sizePolicy().horizontalPolicy(),QSizePolicy::Fixed);
        combo->setMinimumHeight(qMax(30,combo->sizeHint().height()));
    }
    formatGroup->setSizePolicy(QSizePolicy::Preferred,QSizePolicy::Fixed);
    mono=new QCheckBox("Split mono files"); bwf=new QCheckBox("BWF metadata");bwf->setChecked(true);
    verifyFirst=new QCheckBox("Verify source before export");
    reconstructBed=new QCheckBox("Reconstruct bed (experimental — TrueHD only)");
    reconstructBed->setChecked(false);
    reconstructBed->setToolTip("Analyse all metadata and move only unique static point objects at standard 7.1.2 positions into free bed channels. Does not recover the original bed; cinema rendering may differ. Requires the patched bundled decoder.");
    auto* exportLabel=label("Export");exportLabel->setBuddy(mode);
    config->addWidget(exportLabel,0,0);config->addWidget(mode,0,1,1,3);
    auto addOption=[&](const QString& title,QComboBox* field,int r,int c){
        auto* caption=label(title);caption->setBuddy(field);
        config->addWidget(caption,r,c);config->addWidget(field,r,c+1);
    };
    addOption("Speaker layout",layout,1,0);
    addOption("Presentation (TrueHD / MLP)",presentation,2,0);
    addOption("DAMF frame rate",fps,3,0);
    addOption("PCM format",sample,4,0);addOption("PCM container",container,4,2);
    auto* pcmOptions=new QWidget;pcmOptions->setObjectName("pcmExportOptions");
    auto* opts=new QHBoxLayout(pcmOptions);opts->setContentsMargins(0,0,0,0);opts->addWidget(mono);opts->addWidget(bwf);opts->addStretch();
    config->addWidget(pcmOptions,5,0,1,4);
    config->addWidget(reconstructBed,6,0,1,4);
    config->addWidget(verifyFirst,7,0,1,4);
    config->setColumnStretch(1,1);config->setColumnStretch(3,1);
    root->addWidget(formatGroup);
    connect(mode,&QComboBox::currentIndexChanged,this,[this]{updateOptions();});
    connect(container,&QComboBox::currentIndexChanged,this,[this]{updateOptions();});

    auto* outrow=new QHBoxLayout;outrow->addWidget(label("Output directory"));
    output=new QLineEdit(saved.value("output",QDir(QStandardPaths::writableLocation(QStandardPaths::DocumentsLocation)).filePath("Atmos Exports")).toString());
    outrow->addWidget(output,1);browseOutput=new QPushButton("Browse…");outrow->addWidget(browseOutput);
    openOutput=new QPushButton("Open");outrow->addWidget(openOutput);root->addLayout(outrow);
    sameAsSource=new QCheckBox("Same as source");
    sameAsSource->setChecked(saved.value("sameAsSource",false).toBool());
    sameAsSource->setToolTip("Create a separate export folder next to each source file, including when processing a batch.");
    root->addWidget(sameAsSource);
    connect(sameAsSource,&QCheckBox::toggled,this,[this]{
        updateOutputControls(batch||stage!=Stage::Idle);
        saveSettings();
    });
    connect(browseOutput,&QPushButton::clicked,this,[this]{
        if(batch || stage!=Stage::Idle || sameAsSource->isChecked())return;
        auto d=QFileDialog::getExistingDirectory(this,"Output directory",output->text());if(!d.isEmpty())output->setText(d);
    });
    connect(openOutput,&QPushButton::clicked,this,[this]{
        QString selected;
        if(sameAsSource->isChecked()){
            int r=table->currentRow();if(r<0 && table->rowCount()>0)r=0;
            if(r<0 || !table->item(r,SourceColumn)){QMessageBox::information(this,"No source selected","Add or select a source file first.");return;}
            selected=table->item(r,SourceColumn)->data(Qt::UserRole).toString();
        }
        auto dir=outputRootFor(selected);
        if(!dir.isEmpty()&&QDir(dir).exists())QDesktopServices::openUrl(QUrl::fromLocalFile(dir));
        else QMessageBox::information(this,"Output directory","The selected output directory does not exist yet.");
    });
    auto* buttons=new QHBoxLayout;status=label("Ready");buttons->addWidget(status,1);
    cancel=new QPushButton("Cancel");start=new QPushButton("Decode & Export");start->setObjectName("decode");buttons->addWidget(cancel);buttons->addWidget(start);
    root->addLayout(buttons);progress=new QProgressBar;progress->setRange(0,100);progress->setValue(0);root->addWidget(progress);
    auto* logs=new QGroupBox("Activity / bitstream report");auto* loglayout=new QVBoxLayout(logs);
    log=new QPlainTextEdit;log->setReadOnly(true);log->setMaximumBlockCount(3000);log->setFont(QFontDatabase::systemFont(QFontDatabase::FixedFont));
    loglayout->addWidget(log);root->addWidget(logs,1);
    connect(start,&QPushButton::clicked,this,&Window::startBatch);
    connect(cancel,&QPushButton::clicked,this,&Window::stop);
    connect(&process,&QProcess::readyReadStandardOutput,this,&Window::readStdout);
    connect(&process,&QProcess::readyReadStandardError,this,&Window::readStderr);
    connect(&process,&QProcess::finished,this,&Window::finished);
    connect(&process,&QProcess::errorOccurred,this,&Window::processFailed);
    process.setProcessChannelMode(QProcess::SeparateChannels);
    updateOptions();setBusy(false);
}
void Window::chooseTool(QLineEdit* field) {
    auto p=QFileDialog::getOpenFileName(this,"Locate executable",field->text());
    if(!p.isEmpty()) {field->setText(p);saveSettings();}
}
QString Window::bundledTool(const QString& name) const {
    const QDir appDir(QCoreApplication::applicationDirPath());
    QStringList dirs;
#ifdef Q_OS_MACOS
    dirs << appDir.absoluteFilePath("../Helpers");
#endif
    dirs << appDir.absoluteFilePath("tools") << appDir.absolutePath();
    return QStandardPaths::findExecutable(name,dirs);
}
QString Window::resolved(const QLineEdit* field,const QString& name) const {
    if(!field->text().trimmed().isEmpty()) {
        QFileInfo fi(field->text().trimmed());
        return fi.isFile()&&fi.isExecutable()?fi.absoluteFilePath():QString();
    }
    auto bundled=bundledTool(name);
    if(!bundled.isEmpty())return bundled;
    auto path=QStandardPaths::findExecutable(name);
    if(!path.isEmpty())return path;
    return QStandardPaths::findExecutable(name,{"/opt/homebrew/bin","/usr/local/bin","/usr/bin"});
}
bool Window::verifyBundledTools() const {
    for(const auto& name:QStringList{"oadec","ffmpeg","ffprobe"}){
        auto executable=bundledTool(name);
        if(executable.isEmpty()){qCritical()<<"Missing bundled"<<name;return false;}
        QProcess check;
        check.start(executable,{name=="oadec"?"--version":"-version"});
        if(!check.waitForStarted(5000)||!check.waitForFinished(20000)||
            check.exitStatus()!=QProcess::NormalExit||check.exitCode()!=0){
            qCritical()<<"Bundled tool failed:"<<executable<<check.errorString()<<check.readAllStandardError();return false;
        }
        qInfo()<<executable<<check.readAllStandardOutput().split('\n').value(0);
    }
    return true;
}
bool Window::verifyOutputMode(){
    // Smoke test for mixed-directory batches and manual destination fallback.
    QTemporaryDir dir;
    if(!dir.isValid())return false;
    const auto sourceA=dir.filePath("Source A/file.mkv");
    const auto sourceB=dir.filePath("Source B/file.ec3");
    const bool original=sameAsSource->isChecked();
    const QSignalBlocker block(sameAsSource);
    sameAsSource->setChecked(true);updateOutputControls(false);
    const bool automatic=outputRootFor(sourceA)==QFileInfo(sourceA).absolutePath()
        && outputRootFor(sourceB)==QFileInfo(sourceB).absolutePath()
        && outputRootFor(sourceA)!=outputRootFor(sourceB)
        && !output->isEnabled() && !browseOutput->isEnabled();
    sameAsSource->setChecked(false);updateOutputControls(false);
    const bool manual=outputRootFor(sourceA)==outputRootFor(sourceB)
        && output->isEnabled() && browseOutput->isEnabled();
    sameAsSource->setChecked(original);updateOutputControls(false);
    if(!automatic||!manual)return false;

    // The output basename must survive internal dots, spaces and literal brackets.
    const auto nameSource=dir.filePath("Original/Film.v2 [English].thd");
    const auto stem=QStringLiteral("Film.v2 [English]");
    const QDir testDir(dir.path());oa::Options naming;
    if(exportTarget(testDir,nameSource,naming)!=testDir.filePath(stem)||hasExportedAudio(testDir,nameSource,naming))return false;
    writeText(testDir.filePath(stem+".wav"),QByteArray(64,'a'));
    if(!hasExportedAudio(testDir,nameSource,naming))return false;
    naming.mode=oa::Mode::Damf;
    if(exportTarget(testDir,nameSource,naming)!=testDir.filePath(stem))return false;
    for(const auto& suffix:{".atmos",".atmos.audio",".atmos.metadata"})writeText(testDir.filePath(stem+suffix),QByteArray("test"));
    if(!hasExportedAudio(testDir,nameSource,naming))return false;
    naming.mode=oa::Mode::Render;naming.container="caf";
    if(exportTarget(testDir,nameSource,naming)!=testDir.filePath(stem+".caf"))return false;
    writeText(testDir.filePath(stem+".caf"),QByteArray("test"));
    if(!hasExportedAudio(testDir,nameSource,naming))return false;
    naming.mode=oa::Mode::Channels;naming.mono=true;
    if(hasExportedAudio(testDir,nameSource,naming))return false;
    writeText(testDir.filePath(stem+".L.caf"),QByteArray("test"));
    if(!hasExportedAudio(testDir,nameSource,naming))return false;

    // The packaged --smoke-test also exercises the real layout at minimum size.
    // Opening Settings must not clip the export controls; scrolling is allowed.
    const auto previousSize=size();
    const bool settingsWereHidden=settingsPanel->isHidden();
    auto* scroll=findChild<QScrollArea*>("contentScroll");
    if(!scroll)return false;
    resize(minimumSize());
    show();
    QApplication::processEvents();
    bool layoutOk=true;
    const int oldMode=mode->currentIndex();
    for(int selected=0;selected<mode->count();selected++){
        mode->setCurrentIndex(selected);
        const bool pcm=selected==2||selected==3;
        const QList<QPair<QComboBox*,bool>> visibility={{mode,true},{layout,selected==2},{sample,pcm},
            {presentation,selected==3},{container,pcm},{fps,selected==1}};
        for(bool open:{false,true,false}){
            if(settingsPanel->isHidden()==open)toolsButton->click();
            QApplication::processEvents();
            if(settingsPanel->isVisible()!=open||mono->isVisible()!=pcm||bwf->isVisible()!=pcm||reconstructBed->isVisible()==pcm||reconstructBed->isChecked())layoutOk=false;
            for(const auto& pair:visibility){
                auto* combo=pair.first;const bool expected=pair.second;
                if(combo->isVisible()!=expected){qCritical()<<"Wrong export option visibility"<<selected<<combo->currentText();layoutOk=false;}
                for(auto* caption:combo->parentWidget()->findChildren<QLabel*>(QString(),Qt::FindDirectChildrenOnly))
                    if(caption->buddy()==combo&&caption->isVisible()!=expected)layoutOk=false;
                if(!expected)continue;
                scroll->ensureWidgetVisible(combo,0,0);
                QApplication::processEvents();
                const QRect inViewport(combo->mapTo(scroll->viewport(),QPoint(0,0)),combo->size());
                if(combo->height()<qMax(30,combo->sizeHint().height())||
                    !combo->parentWidget()->rect().contains(combo->geometry())||
                    !scroll->viewport()->rect().contains(inViewport)){
                    qCritical()<<"Export control clipped with Settings open:"<<open<<combo->currentText()<<combo->size()<<inViewport;
                    layoutOk=false;
                }
            }
        }
    }
    mode->setCurrentIndex(oldMode);
    settingsPanel->setVisible(!settingsWereHidden);
    resize(previousSize);
    scroll->verticalScrollBar()->setValue(0);
    if(!layoutOk)return false;

    // Exercise both keyboard keys and a row's remove button, without probing media.
    auto* queue=static_cast<SourceQueue*>(table);
    QStringList fixtures;
    for(int i=0;i<5;i++){
        const auto path=dir.filePath(QString("queue-%1.ec3").arg(i));
        QFile fixture(path);
        if(!fixture.open(QIODevice::WriteOnly)||fixture.write("fixture")!=7)return false;
        fixture.close();const QFileInfo info(path);fixtures<<info.absoluteFilePath();queue->appendSource(info);
    }
    setBusy(false);
    auto selectRows=[this](std::initializer_list<int> rows){
        table->setFocus();table->clearSelection();
        for(int r:rows)table->selectionModel()->select(table->model()->index(r,SourceColumn),QItemSelectionModel::Select|QItemSelectionModel::Rows);
    };
    auto pressKey=[this](Qt::Key key){
        QKeyEvent event(QEvent::KeyPress,key,Qt::NoModifier);QApplication::sendEvent(table,&event);
    };
    auto remaining=[this]{
        QStringList paths;
        for(int r=0;r<table->rowCount();r++)paths<<table->item(r,SourceColumn)->data(Qt::UserRole).toString();
        return paths;
    };
    selectRows({0,2});
    setBusy(true);queue->removeSelection();
    if(remaining()!=fixtures){qCritical()<<"Queue changed while processing";return false;}
    setBusy(false);selectRows({0,2});pressKey(Qt::Key_Delete);
    if(remaining()!=QStringList{fixtures[1],fixtures[3],fixtures[4]}){qCritical()<<"Delete did not remove selected sources";return false;}
    selectRows({0,2});
    auto* holder=table->cellWidget(1,RemoveColumn);
    auto* cross=holder?holder->findChild<QToolButton*>("removeSource"):nullptr;
    if(!cross)return false;
    cross->click();
    if(remaining()!=QStringList{fixtures[1],fixtures[4]}){qCritical()<<"Row removal affected the wrong source";return false;}
    selectRows({0,1});pressKey(Qt::Key_Backspace);
    if(table->rowCount()!=0||start->isEnabled()){qCritical()<<"Backspace did not clear selected sources";return false;}
    for(const auto& path:fixtures)if(!QFile::exists(path)){qCritical()<<"Source file removed from disk";return false;}
    qInfo()<<"Source queue Delete, Backspace and row removal checks passed";
    return true;
}
void Window::saveSettings(){
    QSettings s;s.setValue("engine",engine->text());s.setValue("ffmpeg",ffmpeg->text());s.setValue("ffprobe",ffprobe->text());
    s.setValue("output",output->text());s.setValue("sameAsSource",sameAsSource->isChecked());
}
void Window::updateOutputControls(bool busy){
    sameAsSource->setEnabled(!busy);
    output->setEnabled(!busy&&!sameAsSource->isChecked());
    browseOutput->setEnabled(!busy&&!sameAsSource->isChecked());
}
QString Window::outputRootFor(const QString& input) const {
    if(sameAsSource->isChecked())
        return input.isEmpty()?QString():QFileInfo(input).absolutePath();
    return output->text().trimmed().isEmpty()?QString():QDir(output->text()).absolutePath();
}
void Window::updateOptions(){
    const auto selected=static_cast<oa::Mode>(mode->currentIndex());
    const bool pcm=selected==oa::Mode::Render||selected==oa::Mode::Channels;
    // Hide both the control and its paired label; hidden rows leave no empty slots.
    auto showOption=[](QComboBox* field,bool relevant){
        field->setVisible(relevant);field->setEnabled(relevant);
        for(auto* caption:field->parentWidget()->findChildren<QLabel*>(QString(),Qt::FindDirectChildrenOnly))
            if(caption->buddy()==field)caption->setVisible(relevant);
    };
    showOption(layout,selected==oa::Mode::Render);
    showOption(presentation,selected==oa::Mode::Channels);
    showOption(fps,selected==oa::Mode::Damf);
    showOption(sample,pcm);showOption(container,pcm);
    if(auto* pcmOptions=findChild<QWidget*>("pcmExportOptions"))pcmOptions->setVisible(pcm);
    reconstructBed->setVisible(!pcm);reconstructBed->setEnabled(!pcm);
    mono->setEnabled(pcm);
    bwf->setEnabled(pcm && container->currentData().toString()=="wav");
}
void Window::setBusy(bool busy) {
    add->setEnabled(!busy);remove->setEnabled(!busy);table->setEnabled(!busy);
    start->setEnabled(!busy && table->rowCount()>0);cancel->setEnabled(busy && !stopping);
    mode->setEnabled(!busy); updateOutputControls(busy); toolsButton->setEnabled(!busy);
    engine->setEnabled(!busy);ffmpeg->setEnabled(!busy);ffprobe->setEnabled(!busy);
    verifyFirst->setEnabled(!busy);
    if(busy)reconstructBed->setEnabled(false);
    if(busy) {settingsPanel->hide();layout->setEnabled(false);sample->setEnabled(false);container->setEnabled(false);mono->setEnabled(false);bwf->setEnabled(false);fps->setEnabled(false);presentation->setEnabled(false);}
    else updateOptions();
}
void Window::dragEnterEvent(QDragEnterEvent* e){if(stage==Stage::Idle && !batch && e->mimeData()->hasUrls())e->acceptProposedAction();}
void Window::dropEvent(QDropEvent* e){
    if(stage!=Stage::Idle || batch)return;
    QStringList files;for(const auto& url:e->mimeData()->urls())if(url.isLocalFile())files<<url.toLocalFile();
    addFiles(files);e->acceptProposedAction();
}
void Window::closeEvent(QCloseEvent* e){
    if(process.state()!=QProcess::NotRunning || batch){
        if(QMessageBox::question(this,"Cancel processing?","An operation is running. Stop it and close?")!=QMessageBox::Yes){e->ignore();return;}
        stopping=true;jobs.clear();probes.clear();process.kill();process.waitForFinished(3000);
    }
    saveSettings();e->accept();
}
void Window::addFiles(const QStringList& paths){
    if(stage!=Stage::Idle||batch||paths.isEmpty())return;
    stopping=false;
    for(const auto& p:paths){
        QFileInfo fi(p);if(!fi.isFile())continue;
        bool exists=false;
        for(int r=0;r<table->rowCount();r++)if(table->item(r,SourceColumn)->data(Qt::UserRole).toString()==fi.absoluteFilePath()){exists=true;break;}
        if(exists)continue;
        const int r=static_cast<SourceQueue*>(table)->appendSource(fi);
        // Inspect raw tracks with ffprobe too when available; fall back to direct decoding for elementary streams.
        probes.enqueue(r);
    }
    if(!probes.isEmpty()){setBusy(true);nextProbe();}else setBusy(false);
}
void Window::nextProbe(){
    if(stopping||probes.isEmpty()){
        while(!probes.isEmpty()){row=probes.dequeue();setRowStatus("Not scanned");}
        stage=Stage::Idle;row=-1;stopping=false;status->setText("Ready");progress->setRange(0,100);progress->setValue(0);setBusy(false);return;
    }
    row=probes.dequeue();source=table->item(row,SourceColumn)->data(Qt::UserRole).toString();
    auto p=resolved(ffprobe,"ffprobe");
    if(p.isEmpty()){
        stdoutBuffer.clear();setupTracks();QTimer::singleShot(0,this,&Window::nextProbe);return;
    }
    setRowStatus("Scanning");launch(Stage::Probe,p,oa::probe(utf8(source)),"Scanning audio streams…");
}
void Window::setupTracks(){
    auto* combo=qobject_cast<QComboBox*>(table->cellWidget(row,StreamColumn));
    combo->clear();
    QJsonObject j=QJsonDocument::fromJson(stdoutBuffer).object();
    double fileDuration=number(j.value("format").toObject().value("duration"));
    for(const auto& v:j.value("streams").toArray()){
        auto s=v.toObject();auto c=s.value("codec_name").toString();
        if(s.value("codec_type").toString()!="audio"||!oa::supportedCodec(utf8(c)))continue;
        int i=s.value("index").toInt(-1);if(i<0)continue;
        auto tags=s.value("tags").toObject();
        auto title=QString("#%1  %2 · %3 ch · %4 Hz").arg(i).arg(c.toUpper()).arg(s.value("channels").toInt()).arg(s.value("sample_rate").toString());
        auto lang=tags.value("language").toString();if(!lang.isEmpty())title+=" · "+lang;
        auto trackTitle=tags.value("title").toString();if(!trackTitle.isEmpty())title+=" · "+trackTitle;
        combo->addItem(title,i);int n=combo->count()-1;combo->setItemData(n,c,CodecRole);
        double d=number(s.value("duration"));combo->setItemData(n,d>0?d:fileDuration,DurationRole);
    }
    auto rc=rawCodec(source);
    // A raw MLP extension is ambiguous; prefer codec from ffprobe if available.
    if(!rc.isEmpty()){
        auto detected=combo->count()==1?combo->itemData(0,CodecRole).toString():QString();
        if(!detected.isEmpty())rc=detected;
        combo->clear();combo->addItem(rc.toUpper()+" · elementary stream",-1);combo->setItemData(0,rc,CodecRole);
    }
    setRowStatus(combo->count()>0?"Ready":"No supported stream / check FFprobe");
}
void Window::startBatch(){
    if(stage!=Stage::Idle||batch)return;
    if(resolved(engine,"oadec").isEmpty()){settingsPanel->show();QMessageBox::warning(this,"OADEC not found","Install the oadec executable or select it in Tools / Settings.");return;}
    if(!sameAsSource->isChecked()&&(outputRootFor({}).isEmpty()||!QDir().mkpath(outputRootFor({})))){
        QMessageBox::warning(this,"Output directory","Choose a writable output directory.");return;
    }
    options.mode=static_cast<oa::Mode>(mode->currentIndex());options.layout=utf8(layout->currentText());
    options.sample=utf8(sample->currentData().toString());options.presentation=utf8(presentation->currentData().toString());options.container=utf8(container->currentData().toString());
    options.fps=utf8(fps->currentText());options.mono=mono->isChecked();options.bwf=bwf->isChecked();options.reconstructBed=reconstructBed->isChecked()&&(options.mode==oa::Mode::Adm||options.mode==oa::Mode::Damf);doVerify=verifyFirst->isChecked();
    jobs.clear();for(int r=0;r<table->rowCount();r++){
        auto* c=qobject_cast<QComboBox*>(table->cellWidget(r,StreamColumn));if(c&&c->count()>0)jobs.enqueue(r);
    }
    if(jobs.isEmpty()){QMessageBox::information(this,"No sources","Add at least one supported source.");return;}
    saveSettings();totalJobs=jobs.size();completed=failed=0;batch=true;stopping=false;setBusy(true);nextJob();
}
QString Window::makeOutputDir() const {
    auto base=QFileInfo(source).completeBaseName();
    base.replace(QRegularExpression("[^\\p{L}\\p{N}_. -]"),"_");base=base.left(100).trimmed();
    while(base.endsWith('.')||base.endsWith(' '))base.chop(1);
    if(base.isEmpty())base="source";
    const auto root=outputRootFor(source);
    if(root.isEmpty()||!QDir(root).exists())return {};
    QDir dest(root);
    auto prefix=base+(stream>=0?QString("_a%1").arg(stream):"")+"_OADEC_"+QDateTime::currentDateTime().toString("yyyyMMdd_HHmmss");
    for(int j=0;j<1000;j++){
        auto name=prefix+(j?QString("_%1").arg(j):"");
        if(dest.mkdir(name))return dest.absoluteFilePath(name);
    }
    return {};
}
void Window::nextJob(){
    if(stopping||jobs.isEmpty()){
        const auto message=QString("%1 complete · %2 failed%3").arg(completed).arg(failed).arg(stopping?" · Cancelled":"");
        while(!jobs.isEmpty()){row=jobs.dequeue();setRowStatus("Skipped");}
        batch=false;stopping=false;stage=Stage::Idle;row=-1;status->setText(message);progress->setRange(0,100);progress->setValue(completed+failed==totalJobs?100:0);setBusy(false);return;
    }
    row=jobs.dequeue();source=table->item(row,SourceColumn)->data(Qt::UserRole).toString();
    auto* c=qobject_cast<QComboBox*>(table->cellWidget(row,StreamColumn));codec=c->currentData(CodecRole).toString();
    stream=c->currentData().toInt();duration=c->currentData(DurationRole).toDouble();
    jobLog.clear();jobWarnings=false;jobDir.clear();raw.clear();staging.reset();reportPath.clear();
    append("\n--- "+source+" ---");
    jobDir=makeOutputDir();if(jobDir.isEmpty()){endJob(false,"Cannot create output folder");return;}
    const auto marker=QDir(jobDir).filePath("INCOMPLETE.txt");writeText(marker,"Processing not yet completed successfully.\n");
    if(!QFile::exists(marker)){endJob(false,"Cannot write output folder");return;}
    if(stream<0){raw=source;beginInfo();return;}
    auto tool=resolved(ffmpeg,"ffmpeg");
    if(tool.isEmpty()){endJob(false,"FFmpeg not found; select it in Tools / Settings");return;}
    staging=std::make_unique<QTemporaryDir>(QDir(jobDir).filePath(".source-XXXXXX"));
    if(!staging->isValid()){endJob(false,"Cannot create extraction directory");return;}
    raw=staging->filePath("source"+QString::fromStdString(oa::suffixFor(utf8(codec))));
    setRowStatus("Extracting");launch(Stage::Demux,tool,oa::demux(utf8(source),stream,utf8(codec),utf8(raw)),"Extracting selected stream (no re-encode)…");
}
void Window::beginInfo(){
    setRowStatus("Analysing");launch(Stage::Info,resolved(engine,"oadec"),oa::info(utf8(raw)),"Inspecting codec and Atmos metadata…");
}
void Window::beginDecode(){
    QDir d(jobDir);const auto target=exportTarget(d,source,options);
    reportPath=d.filePath("decode-report.json");
    if(options.reconstructBed&&codec!="truehd")
        append("Experimental bed reconstruction is TrueHD-only; preserving original objects for this source.");
    try{
        auto args=oa::decode(utf8(raw),utf8(target),utf8(reportPath),utf8(d.filePath("metadata-loss.json")),utf8(codec),options);
        setRowStatus("Decoding");launch(Stage::Decode,resolved(engine,"oadec"),args,"Decoding / writing output…");
    }catch(const std::exception& ex){endJob(false,QString::fromUtf8(ex.what()));}
}
void Window::launch(Stage s,const QString& tool,const oa::Args& args,const QString& message){
    stage=s;stdoutBuffer.clear();lineBuffer.clear();status->setText(message);
    progress->setRange(0,0);
    append(tool+" "+strings(args).join(" "));
    process.setProgram(tool);process.setArguments(strings(args));process.start();
}
void Window::readStdout(){
    auto data=process.readAllStandardOutput();
    if(stage==Stage::Probe||stage==Stage::Info||stage==Stage::Verify){stdoutBuffer+=data;return;}
    lineBuffer+=data;qsizetype i;
    while((i=lineBuffer.indexOf('\n'))>=0){auto line=lineBuffer.left(i).trimmed();lineBuffer.remove(0,i+1);parseLine(line);}
}
void Window::readStderr(){
    auto data=process.readAllStandardError();if(!data.isEmpty())append(QString::fromUtf8(data).trimmed());
}
void Window::parseLine(const QByteArray& line){
    if(line.isEmpty())return;
    if(stage==Stage::Demux){
        if(line.startsWith("out_time_us=")&&duration>0){
            auto n=line.mid(12).toDouble();progress->setRange(0,100);progress->setValue(qBound(0,int(n/1000000.0/duration*100),99));
        }
        return;
    }
    auto obj=QJsonDocument::fromJson(line).object();auto type=obj.value("type").toString();
    if(type=="progress"){
        double total=number(obj.value("total"));
        double done=number(obj.value("bytes"));
        if(!obj.contains("bytes"))done=number(obj.value("done"));
        if(total>0){progress->setRange(0,100);progress->setValue(qBound(0,int(done/total*100),99));}
    }else if(type=="warning"||type=="error"||type=="finish"){
        if(type=="warning" && obj.value("severity").toString()!="info")jobWarnings=true;
        append(QString::fromUtf8(line));
    }
}
void Window::finished(int exitCode,QProcess::ExitStatus exitStatus){
    readStdout();readStderr();if(!lineBuffer.isEmpty())parseLine(lineBuffer.trimmed());
    auto last=stage;stage=Stage::Idle;
    if(stopping){
        if(batch)endJob(false,"Cancelled");else{setRowStatus("Scan cancelled");nextProbe();}return;
    }
    bool ok=exitStatus==QProcess::NormalExit&&exitCode==0;
    if(last==Stage::Probe){setupTracks();QTimer::singleShot(0,this,&Window::nextProbe);return;}
    if(last==Stage::Info){
        append(QString::fromUtf8(stdoutBuffer));writeText(QDir(jobDir).filePath("source-info.txt"),stdoutBuffer);
    }
    if(last==Stage::Verify)writeText(QDir(jobDir).filePath("verify-report.json"),stdoutBuffer);
    if(!ok){
        if(last==Stage::Decode){
            QStringList files;
            for(const auto& file:QDir(jobDir).entryInfoList(QDir::Files))
                files<<QString("%1 (%2 bytes)").arg(file.fileName()).arg(file.size());
            append("Files present after failed export:\n"+files.join("\n"));
        }
        endJob(false,QString("Process exited with code %1 — see activity log").arg(exitCode));return;
    }
    if(last==Stage::Demux){beginInfo();return;}
    if(last==Stage::Info){
        if(doVerify){setRowStatus("Verifying");launch(Stage::Verify,resolved(engine,"oadec"),{"verify",utf8(raw),"--json"},"Verifying source integrity…");}
        else beginDecode();
        return;
    }
    if(last==Stage::Verify){beginDecode();return;}
    if(last==Stage::Decode){
        // Do not claim success from process exit alone: check expected artifacts.
        QDir d(jobDir);bool exists=hasExportedAudio(d,source,options)&&QFileInfo(reportPath).size()>0;
        if(options.mode==oa::Mode::Adm||options.mode==oa::Mode::Damf)
            exists=exists&&QFileInfo(d.filePath("metadata-loss.json")).size()>0;
        endJob(exists,exists?(jobWarnings?"Complete — review warnings":"Complete"):"Expected output or report missing");
    }
}
void Window::processFailed(QProcess::ProcessError e){
    if(e!=QProcess::FailedToStart)return; // crashed processes also emit finished
    auto last=stage;stage=Stage::Idle;append(process.errorString());
    if(last==Stage::Probe){stdoutBuffer.clear();setupTracks();QTimer::singleShot(0,this,&Window::nextProbe);}
    else endJob(false,"Executable failed to start");
}
void Window::endJob(bool success,const QString& message){
    append(message);setRowStatus(message);
    if(success)completed++;else failed++;
    if(!jobDir.isEmpty()){
        writeText(QDir(jobDir).filePath("activity.log"),jobLog.toUtf8());
        if(success)QFile::remove(QDir(jobDir).filePath("INCOMPLETE.txt"));
        else writeText(QDir(jobDir).filePath("INCOMPLETE.txt"),message.toUtf8());
        if(auto* item=table->item(row,StatusColumn))item->setToolTip(jobDir+"\n"+message);
    }
    staging.reset();stage=Stage::Idle;
    QTimer::singleShot(0,this,&Window::nextJob);
}
void Window::stop(){
    if(stage==Stage::Idle&&!batch)return;
    stopping=true;cancel->setEnabled(false);status->setText("Stopping…");
    if(process.state()!=QProcess::NotRunning){process.terminate();QTimer::singleShot(1500,this,[this]{if(stopping&&process.state()!=QProcess::NotRunning)process.kill();});}
}
void Window::setRowStatus(const QString& message){if(row>=0&&row<table->rowCount())if(auto* i=table->item(row,StatusColumn))i->setText(message);}
void Window::append(const QString& text){
    if(text.isEmpty())return;
    log->appendPlainText(text);
    if(batch){jobLog+=text+"\n";if(jobLog.size()>2000000)jobLog=jobLog.right(1500000);}
}
