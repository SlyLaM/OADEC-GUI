#pragma once
#include "commands.h"
#include <QMainWindow>
#include <QProcess>
#include <QTemporaryDir>
#include <QQueue>
#include <memory>
class QComboBox; class QCheckBox; class QLabel; class QLineEdit;
class QPlainTextEdit; class QProgressBar; class QPushButton; class QTableWidget;
class QDragEnterEvent; class QDropEvent; class QCloseEvent;

class Window final : public QMainWindow {
    Q_OBJECT
public:
    explicit Window(QWidget* parent=nullptr);
    bool verifyBundledTools() const;
    bool verifyOutputMode();
protected:
    void dragEnterEvent(QDragEnterEvent*) override;
    void dropEvent(QDropEvent*) override;
    void closeEvent(QCloseEvent*) override;
private:
    enum class Stage { Idle, Probe, Demux, Info, Verify, Decode };
    QTableWidget* table;
    QComboBox *mode,*layout,*sample,*presentation,*container,*fps;
    QCheckBox *mono,*bwf,*verifyFirst,*sameAsSource,*reconstructBed;
    QLineEdit *output,*engine,*ffmpeg,*ffprobe;
    QLabel *status,*detail;
    QProgressBar* progress;
    QPushButton *add,*remove,*start,*cancel,*toolsButton,*openOutput,*browseOutput;
    QPlainTextEdit* log;
    QWidget* settingsPanel;
    QProcess process;
    Stage stage=Stage::Idle;
    QQueue<int> probes, jobs;
    int row=-1, stream=-1, completed=0, failed=0, totalJobs=0;
    double duration=0;
    bool stopping=false, batch=false, jobWarnings=false;
    QString source,codec,raw,jobDir,reportPath;
    QByteArray stdoutBuffer, lineBuffer;
    QString jobLog;
    std::unique_ptr<QTemporaryDir> staging;
    oa::Options options;
    bool doVerify=false;
    void addFiles(const QStringList&);
    void nextProbe();
    void nextJob();
    void launch(Stage,const QString&,const oa::Args&,const QString&);
    void readStdout();
    void readStderr();
    void parseLine(const QByteArray&);
    void finished(int,QProcess::ExitStatus);
    void processFailed(QProcess::ProcessError);
    void setupTracks();
    void beginInfo();
    void beginDecode();
    void endJob(bool,const QString&);
    void setBusy(bool);
    void setRowStatus(const QString&);
    void append(const QString&);
    void updateOptions();
    void chooseTool(QLineEdit*);
    void stop();
    void saveSettings();
    QString resolved(const QLineEdit*,const QString&) const;
    QString makeOutputDir() const;
    QString outputRootFor(const QString&) const;
    QString bundledTool(const QString&) const;
    void updateOutputControls(bool busy);
    void startBatch();
};
