// codeos-gui: the full-screen CodeOS app. Edit, compile and run C++ programs.
//
// It never runs user code itself. Compiling and running both go through
// codeos-run, and this window shows the output and the report it prints.

#include <QtWidgets>

#include <sys/mount.h>
#include <sys/stat.h>
#include <unistd.h>

#include <array>
#include <cerrno>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <functional>

// The projects folder belongs to root, so sandboxed programs can read the source
// files but not change them, or replace one with a link to a system file that
// this app (running as root) would then overwrite.
const QString PROJECTS = "/data/jail/projects/";      // as this app sees it
const QString PROJECTS_IN_JAIL = "/projects/";        // the same folder inside the jail
const QString PROGRAM = "/home/sandbox/program";      // compiled program, inside the jail

const QString INPUT_FILE = "/tmp/codeos-input";       // the Input box; outside the jail

// The FAT partition other computers can open. Mounted only while exporting, so
// pulling the USB out later cannot damage it.
const char *EXPORT_DEVICE = "/dev/disk/by-partlabel/codeos-export";
const char *EXPORT_FOLDER = "/tmp/export";

const uint SANDBOX_UID = 1000;  // the user codeos-run runs programs as

const char *EXAMPLE = R"(#include <iostream>

int main() {
    std::cout << "Hello from CodeOS!" << std::endl;
    return 0;
}
)";

// The limits of codeos-run, always in this order.
using Limits = std::array<int, 5>;
struct LimitInfo {
    const char *label, *option, *unit;
    int max;
};
const LimitInfo LIMITS[] = {
    {"CPU time", "--cpu", " s", 60},     {"Real time", "--wall", " s", 120},
    {"Memory", "--mem", " MB", 1024},    {"Processes", "--procs", "", 256},
    {"Output", "--output", " KB", 1024},
};
const Limits DEFAULT_LIMITS = {2, 5, 256, 32, 64};
const Limits COMPILE_LIMITS = {20, 60, 1024, 32, 64};  // g++ needs more than a normal program

struct Test {
    const char *name;
    const char *expected;  // the outcome that shows the sandbox worked
};
const Test TESTS[] = {
    {"infinite-loop", "CPU LIMIT"},        {"sleep-forever", "TIME LIMIT (wall clock)"},
    {"memory-bomb", "EXITED with code 1"}, {"fork-bomb", "TIME LIMIT (wall clock)"},
    {"output-flood", "OUTPUT LIMIT"},      {"file-network-access", "EXITED with code 0"},
};
const int TEST_COUNT = std::size(TESTS);

// The theme: ink outlines and hard shadows on a dotted desktop.
const QColor INK("#12182b"), DESKTOP("#b8c4de"), DOT("#9fadcd"), GOOD("#1b7f3b"), BAD("#b3261e");
const int BORDER = 2, SHADOW = 5;

const char *STYLE = R"(
    * { font-family: "DejaVu Sans"; font-size: 14px; color: #12182b; }
    QDialog { background: #f4f6fc; border: 2px solid #12182b; }

    QWidget#bar { background: #f4f6fc; border-bottom: 2px solid #12182b; }
    QLabel#title { font-size: 18px; font-weight: bold; padding: 0 16px; }

    QPushButton { background: #f4f6fc; border: 2px solid #12182b; padding: 7px 14px; }
    QPushButton:hover { background: #dde4f0; }
    QPushButton:pressed { background: #1c3fd7; color: white; }
    QPushButton:disabled { color: #8590ab; }
    QWidget#bar QPushButton { border: none; border-left: 2px solid #12182b; padding: 11px 14px; }
    QWidget#bar QPushButton#runTests { border-right: 2px solid #12182b; }
    QPushButton#run { background: #ff8a3c; font-weight: bold; }
    QPushButton#run:hover { background: #ffa265; }
    QPushButton#run:disabled { background: #dde4f0; }

    QLabel#caption { background: #dde4f0; border-bottom: 2px solid #12182b;
                     font-weight: bold; padding: 6px 10px; }
    QLabel#activeCaption { background: #1c3fd7; border-bottom: 2px solid #12182b; color: white;
                           font-weight: bold; padding: 6px 10px; }
    QWidget#body { background: #f4f6fc; }
    QWidget#body QPushButton { padding: 4px; }
    QWidget#card { background: #ff8a3c; }
    QLabel#outcome { font-size: 16px; font-weight: bold; }

    QPlainTextEdit, QListWidget, QTableWidget { background: white; border: none; }
    QPlainTextEdit { font-family: "DejaVu Sans Mono"; padding: 4px;
                     selection-background-color: #1c3fd7; selection-color: white; }
    QPlainTextEdit#terminal { background: #12182b; color: #e6ebf7; }
    QLabel#position { background: #f4f6fc; border-top: 2px solid #12182b; padding: 4px 10px; }
    QListWidget::item { padding: 5px 6px; }
    QListWidget::item:selected { background: #1c3fd7; color: white; }
    QLineEdit { background: white; border: 2px solid #12182b; padding: 2px 4px; }
    QSpinBox:disabled { color: #8590ab; }
    QTableWidget { gridline-color: #dde4f0; }
    QHeaderView::section { background: #f4f6fc; border: none;
                           border-bottom: 2px solid #12182b; padding: 4px; }
)";

// A fixed "window": title, content, ink outline and hard shadow.
class Panel : public QWidget {
public:
    Panel(const QString &title, QWidget *content, bool active = false) {
        auto *caption = new QLabel(title);
        caption->setObjectName(active ? "activeCaption" : "caption");
        auto *layout = new QVBoxLayout(this);
        layout->setSpacing(0);
        // The margins leave room for what paintEvent draws around the content.
        layout->setContentsMargins(BORDER, BORDER, BORDER + SHADOW, BORDER + SHADOW);
        layout->addWidget(caption);
        layout->addWidget(content, 1);
    }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.fillRect(rect().adjusted(SHADOW, SHADOW, 0, 0), INK);    // shadow
        painter.fillRect(rect().adjusted(0, 0, -SHADOW, -SHADOW), INK);  // outline
    }
};

// Colours C++ code. Qt calls highlightBlock for each line that changes.
class Highlighter : public QSyntaxHighlighter {
public:
    using QSyntaxHighlighter::QSyntaxHighlighter;

protected:
    void highlightBlock(const QString &line) override {
        // Later rules win, so strings and comments override keywords.
        static const std::pair<QRegularExpression, QColor> rules[] = {
            {QRegularExpression("\\b(auto|bool|break|case|char|class|const|continue|default|delete|"
                                "do|double|else|enum|false|float|for|if|int|long|namespace|new|"
                                "nullptr|private|public|return|short|sizeof|static|struct|switch|"
                                "template|this|true|typename|unsigned|using|void|while)\\b"),
             QColor("#1c3fd7")},
            {QRegularExpression("\\b[0-9][0-9.]*\\b"), QColor("#b34700")},
            {QRegularExpression("^\\s*#.*"), QColor("#7a2aa8")},
            {QRegularExpression("\"(\\\\.|[^\"\\\\])*\"|'(\\\\.|[^'\\\\])*'"), QColor("#1b7f3b")},
            {QRegularExpression("//.*"), QColor("#69748f")},
        };
        for (const auto &[pattern, color] : rules)
            for (auto it = pattern.globalMatch(line); it.hasNext();) {
                auto match = it.next();
                setFormat(match.capturedStart(), match.capturedLength(), color);
            }
    }
};

// A small graph of how close a program is to one limit. The dashed line is the limit.
class Graph : public QWidget {
public:
    Graph() { setMinimumHeight(36); }
    void add(double share) { samples << share; update(); }  // share of the limit; 1 = at the limit
    void clear() { samples.clear(); update(); }

protected:
    void paintEvent(QPaintEvent *) override {
        QPainter painter(this);
        painter.fillRect(rect(), INK);
        QRect box = rect().adjusted(BORDER, BORDER, -BORDER, -BORDER);
        painter.fillRect(box, Qt::white);
        double limitHeight = box.height() * 0.85;  // leaves some room above the line
        // All samples share the width. When there are more samples than pixels, each
        // pixel shows the highest one, so short peaks stay visible.
        qsizetype columns = std::max<qsizetype>(samples.size(), 50);
        for (int x = 0; x < box.width(); x++) {
            double peak = 0;
            for (qsizetype i = x * columns / box.width();
                 i < samples.size() && i <= ((x + 1) * columns - 1) / box.width(); i++)
                peak = std::max(peak, samples[i]);
            int height = std::min(box.height(), int(std::ceil(peak * limitHeight)));
            painter.fillRect(box.left() + x, box.bottom() + 1 - height, 1, height,
                             peak >= 0.95 ? BAD : QColor("#1c3fd7"));
        }
        painter.setPen(QPen(INK, 1, Qt::DashLine));
        int y = box.bottom() + 1 - int(limitHeight);
        painter.drawLine(box.left(), y, box.right(), y);
    }

private:
    QList<double> samples;
};

class MainWindow : public QWidget {
public:
    MainWindow() {
        buildLayout();

        connect(&process, &QProcess::readyRead, this, [this] {
            raw += process.readAll();
            // Only the end while it runs: redrawing everything for each new piece
            // freezes the app when a program prints a lot. finished() shows it all.
            output->setPlainText(QString::fromUtf8(raw.right(4096)));
            output->moveCursor(QTextCursor::End);
        });
        connect(&process, &QProcess::finished, this, [this] { finished(); });
        connect(&process, &QProcess::errorOccurred, this, [this](QProcess::ProcessError e) {
            if (e != QProcess::FailedToStart) return;  // other errors also emit finished
            setBusy(false);
            showOutcome("codeos-run could not start", false);
        });
        connect(files, &QListWidget::currentTextChanged, this, [this](const QString &name) {
            if (name != current && save()) load(name);
        });

        QDir().mkpath(PROJECTS);
        connect(&monitor, &QTimer::timeout, this, [this] { sample(); });
        openFirst();
        setBusy(false);
    }

protected:
    void paintEvent(QPaintEvent *) override {  // the dotted desktop
        QPixmap tile(10, 10);
        tile.fill(DESKTOP);
        QPainter(&tile).fillRect(0, 0, 2, 2, DOT);
        QPainter(this).drawTiledPixmap(rect(), tile);
    }

private:
    QProcess process;                     // the codeos-run that is active, if any
    QByteArray raw;                       // everything it has printed so far
    std::function<void(bool)> whenDone;   // what to do when it ends; true = success
    QString outcomeText;                  // from the last report
    QMap<QString, QString> report;        // the last report, e.g. "wall time" -> "2.0 s"
    bool stopping = false;                // the user pressed Stop
    QTimer monitor;                       // calls sample() while something runs
    QElapsedTimer clock;                  // time since the current run started
    Limits active = DEFAULT_LIMITS;       // limits of the current run
    QString current;                      // name of the open file
    QString program;                      // the .cpp to compile; stays while a .h is open

    QListWidget *files;
    QPlainTextEdit *editor, *input, *output;
    QLabel *outcome, *details, *position;
    QWidget *card;                        // holds the result
    QTableWidget *tests;
    QSpinBox *limits[std::size(LIMITS)];
    Graph *graphs[std::size(LIMITS)];
    QPushButton *stop;
    QList<QWidget *> lockedWhileBusy;

    // ---------- Layout ----------

    QPushButton *button(QBoxLayout *layout, const QString &text, const QString &key,
                        std::function<void()> action, bool lock = true) {
        auto *b = new QPushButton(key.isEmpty() ? text : text + " (" + key + ")");
        b->setShortcut(QKeySequence(key));
        b->setFocusPolicy(Qt::NoFocus);  // keep typing in the editor after a click
        connect(b, &QPushButton::clicked, this, action);
        layout->addWidget(b);
        if (lock) lockedWhileBusy << b;
        return b;
    }

    void buildLayout() {
        auto *barWidget = new QWidget;
        barWidget->setObjectName("bar");
        auto *bar = new QHBoxLayout(barWidget);
        bar->setContentsMargins(0, 0, 0, BORDER);  // keeps the bottom line visible
        bar->setSpacing(0);
        auto *title = new QLabel("CodeOS");
        title->setObjectName("title");
        bar->addWidget(title);
        button(bar, "New", "Ctrl+N", [this] { newFile(); });
        button(bar, "Save", "Ctrl+S", [this] { save(); });
        button(bar, "Compile", "F7", [this] { compile([](bool) {}); });
        button(bar, "Run", "F5", [this] { compileAndRun(); })->setObjectName("run");
        stop = button(bar, "Stop", "F8", [this] { stopping = true; process.kill(); }, false);
        button(bar, "Run tests", "F9", [this] { runTest(0); })->setObjectName("runTests");
        bar->addStretch();
        button(bar, "Text mode", "", [this] { if (save()) qApp->quit(); });
        button(bar, "Power off", "", [this] { powerOff(); });

        files = new QListWidget;
        lockedWhileBusy << files;
        auto *filesBody = new QWidget;
        filesBody->setObjectName("body");
        auto *filesLayout = new QVBoxLayout(filesBody);
        filesLayout->setContentsMargins(0, 0, 0, 6);
        filesLayout->addWidget(files);
        auto *fileButtons = new QVBoxLayout;
        fileButtons->setContentsMargins(6, 0, 6, 0);
        filesLayout->addLayout(fileButtons);
        button(fileButtons, "Rename", "", [this] { renameFile(); });
        button(fileButtons, "Delete", "", [this] { deleteFile(); });
        button(fileButtons, "Export", "", [this] { exportFiles(); });
        editor = new QPlainTextEdit;
        editor->setTabStopDistance(4 * 8.4);
        editor->setLineWrapMode(QPlainTextEdit::NoWrap);
        new Highlighter(editor->document());
        position = new QLabel;
        position->setObjectName("position");
        connect(editor, &QPlainTextEdit::cursorPositionChanged, this, [this] {
            auto c = editor->textCursor();
            position->setText(QString("%1    line %2, column %3")
                                  .arg(current).arg(c.blockNumber() + 1).arg(c.columnNumber() + 1));
        });
        input = new QPlainTextEdit;
        input->setPlaceholderText("What cin will read.\nType it before Run.");
        output = new QPlainTextEdit;
        output->setObjectName("terminal");
        output->setReadOnly(true);
        output->setPlaceholderText("Program output appears here");

        auto *editorPane = new QWidget;
        auto *editorLayout = new QVBoxLayout(editorPane);
        editorLayout->setContentsMargins(0, 0, 0, 0);
        editorLayout->setSpacing(0);
        editorLayout->addWidget(editor);
        editorLayout->addWidget(position);
        auto *center = new QSplitter(Qt::Vertical);
        center->addWidget(new Panel("Editor", editorPane, true));
        auto *console = new QSplitter;
        console->setHandleWidth(10);
        console->addWidget(new Panel("Input", input));
        console->addWidget(new Panel("Output", output));
        console->setSizes({200, 500});
        center->addWidget(console);
        center->setHandleWidth(10);
        center->setSizes({650, 350});

        auto *side = new QWidget;
        auto *sideLayout = new QVBoxLayout(side);
        sideLayout->setContentsMargins(0, 0, 0, 0);
        sideLayout->setSpacing(10);
        auto *limitsBody = new QWidget;
        limitsBody->setObjectName("body");
        auto *grid = new QGridLayout(limitsBody);
        grid->setVerticalSpacing(4);
        grid->setColumnStretch(2, 1);  // extra width goes to the graphs
        for (int i = 0; i < int(std::size(LIMITS)); i++) {
            limits[i] = new QSpinBox;
            limits[i]->setRange(1, LIMITS[i].max);
            limits[i]->setValue(DEFAULT_LIMITS[i]);
            limits[i]->setSuffix(LIMITS[i].unit);
            lockedWhileBusy << limits[i];
            graphs[i] = new Graph;
            grid->addWidget(new QLabel(LIMITS[i].label), i, 0);
            grid->addWidget(limits[i], i, 1);
            grid->addWidget(graphs[i], i, 2);
        }
        sideLayout->addWidget(new Panel("Limits for Run, and live usage", limitsBody));
        outcome = new QLabel("Nothing run yet");
        outcome->setObjectName("outcome");
        outcome->setWordWrap(true);
        details = new QLabel;
        details->setWordWrap(true);
        card = new QWidget;
        card->setObjectName("card");
        auto *cardLayout = new QVBoxLayout(card);
        cardLayout->addWidget(outcome);
        cardLayout->addWidget(details);
        sideLayout->addWidget(new Panel("Result", card));
        tests = new QTableWidget(TEST_COUNT, 3);
        tests->setHorizontalHeaderLabels({"Test", "Outcome", "Contained"});
        tests->verticalHeader()->hide();
        tests->setEditTriggers(QAbstractItemView::NoEditTriggers);
        tests->setSelectionMode(QAbstractItemView::NoSelection);
        tests->setFocusPolicy(Qt::NoFocus);
        tests->horizontalHeader()->setSectionResizeMode(1, QHeaderView::Stretch);
        for (int i = 0; i < TEST_COUNT; i++) setCell(i, 0, TESTS[i].name);
        tests->resizeColumnToContents(0);
        sideLayout->addWidget(new Panel("Sandbox tests (default limits)", tests), 1);

        auto *main = new QSplitter;
        main->setContentsMargins(12, 12, 12, 12);
        main->setHandleWidth(10);
        main->addWidget(new Panel("Files", filesBody));
        main->addWidget(center);
        main->addWidget(side);
        main->setSizes({160, 700, 420});
        main->setStretchFactor(1, 1);  // extra width goes to the editor

        auto *layout = new QVBoxLayout(this);
        layout->setContentsMargins(0, 0, 0, 0);
        layout->setSpacing(0);
        layout->addWidget(barWidget);
        layout->addWidget(main, 1);
    }

    void setCell(int row, int column, const QString &text, const QColor &color = INK) {
        auto *item = new QTableWidgetItem(text);
        item->setForeground(color);
        tests->setItem(row, column, item);
    }

    void setBusy(bool busy) {
        for (auto *w : lockedWhileBusy) w->setEnabled(!busy);
        editor->setReadOnly(busy);
        input->setReadOnly(busy);
        stop->setEnabled(busy);
        if (busy) monitor.start(40);  // milliseconds
        else monitor.stop();
    }

    void showOutcome(const QString &text, bool good) {
        outcome->setText(text);
        card->setStyleSheet(good ? "" : "* { background: #b3261e; color: white; }");
        details->clear();
    }

    // ---------- Files ----------

    QStringList sourceFiles(const QString &pattern) {
        return QDir(PROJECTS).entryList({pattern}, QDir::Files, QDir::Name);
    }

    void refreshFiles() {
        QSignalBlocker quiet(files);  // do not trigger a reload while rebuilding the list
        files->clear();
        files->addItems(sourceFiles("*.cpp") + sourceFiles("*.h"));
        for (auto *item : files->findItems(current, Qt::MatchExactly)) files->setCurrentItem(item);
    }

    // Opens the first program, creating the example if there is none.
    void openFirst() {
        if (sourceFiles("*.cpp").isEmpty()) {
            current = "hello.cpp";
            editor->setPlainText(EXAMPLE);
            save();
        }
        load(sourceFiles("*.cpp").value(0));
        refreshFiles();
    }

    void load(const QString &name) {
        QFile file(PROJECTS + name);
        if (!file.open(QIODevice::ReadOnly)) return;
        current = name;
        if (name.endsWith(".cpp")) program = name;
        editor->setPlainText(QString::fromUtf8(file.readAll()));
        emit editor->cursorPositionChanged();  // show the new name under the editor
        editor->setFocus();
    }

    // QSaveFile writes a temporary file and then renames it, so a full disk cannot
    // leave a half-written source file.
    bool save() {
        QSaveFile file(PROJECTS + current);
        bool ok = file.open(QIODevice::WriteOnly) &&
                  file.write(editor->toPlainText().toUtf8()) >= 0 && file.commit();
        if (!ok) QMessageBox::warning(this, "Save failed", file.errorString());
        return ok;
    }

    // Asks for a file name. Returns "" if cancelled or not allowed.
    QString askName(const QString &title, const QString &old = "") {
        QString name = QInputDialog::getText(this, title, "Name (end it with .h for a header):",
                                             QLineEdit::Normal, old);
        if (name.isEmpty()) return "";
        if (!name.endsWith(".cpp") && !name.endsWith(".h")) name += ".cpp";
        // Also rejects "/" and "..", so files always stay in the projects folder.
        static const QRegularExpression valid("^[A-Za-z0-9_][A-Za-z0-9_-]*\\.(cpp|h)$");
        if (valid.match(name).hasMatch()) return name;
        QMessageBox::warning(this, title, "Please use only letters, digits, - and _.");
        return "";
    }

    void newFile() {
        QString name = askName("New file");
        if (name.isEmpty() || !save()) return;
        if (!QFile::exists(PROJECTS + name)) {
            current = name;
            editor->setPlainText(name.endsWith(".h") ? "#pragma once\n\n" : EXAMPLE);
            if (!save()) return;
        }
        load(name);
        refreshFiles();
    }

    void renameFile() {
        QString name = askName("Rename", current);
        if (name.isEmpty() || name == current || !save()) return;
        if (!QFile::rename(PROJECTS + current, PROJECTS + name)) {  // never replaces a file
            QMessageBox::warning(this, "Rename", "Could not rename. Is the name already used?");
            return;
        }
        if (program == current && name.endsWith(".h")) return openFirst();  // needs a new program
        load(name);
        refreshFiles();
    }

    void deleteFile() {
        if (QMessageBox::question(this, "Delete", "Delete " + current + " for good?") !=
            QMessageBox::Yes)
            return;
        if (!QFile::remove(PROJECTS + current)) {
            QMessageBox::warning(this, "Delete", "Could not delete " + current);
            return;
        }
        if (program == current) return openFirst();
        load(program);
        refreshFiles();
    }

    // Copies every file to a new folder on the FAT partition.
    void exportFiles() {
        if (!save()) return;
        QDir().mkpath(EXPORT_FOLDER);
        if (mount(EXPORT_DEVICE, EXPORT_FOLDER, "vfat", MS_NOSUID | MS_NODEV | MS_NOEXEC, nullptr)) {
            QMessageBox::warning(this, "Export", QString("Could not open the CODEOS drive: ") +
                                                     strerror(errno));
            return;
        }
        // A new folder each time, so files edited on another computer are never replaced.
        int number = 1;
        QString folder;
        do folder = QString("export-%1").arg(number++);
        while (QFile::exists(EXPORT_FOLDER + ("/" + folder)));
        QString target = EXPORT_FOLDER + ("/" + folder + "/");
        QDir().mkpath(target);
        QStringList names = sourceFiles("*.cpp") + sourceFiles("*.h"), failed;
        for (const QString &name : names)
            if (!QFile::copy(PROJECTS + name, target + name)) failed << name;
        // Unmounting also writes everything to the USB.
        if (umount(EXPORT_FOLDER)) failed << QString("(closing the drive: %1)").arg(strerror(errno));
        if (failed.isEmpty())
            QMessageBox::information(this, "Export",
                                     QString("Copied %1 file(s) to the folder %2.\n\nPower off, then "
                                             "open the CODEOS drive on any computer.")
                                         .arg(names.size()).arg(folder));
        else
            QMessageBox::warning(this, "Export", "Not exported: " + failed.join(", "));
    }

    // ---------- Live monitor ----------

    void clearGraphs() {
        for (auto *graph : graphs) graph->clear();
    }

    // Adds one point to each graph. The kernel describes every process in /proc, and
    // on CodeOS only sandboxed programs belong to the sandbox user.
    void sample() {
        double cpu = 0, memory = 0;  // of the largest process, as these limits are per process
        int processes = 0;
        for (const QFileInfo &entry : QDir("/proc").entryInfoList(QDir::Dirs | QDir::NoDotAndDotDot)) {
            if (entry.ownerId() != SANDBOX_UID) continue;
            std::ifstream file((entry.filePath() + "/stat").toStdString());
            std::string line;
            if (!std::getline(file, line)) continue;  // it has just ended
            // The name is in brackets and may contain spaces, so count fields after it.
            QStringList field = QString::fromStdString(line.substr(line.rfind(')') + 2)).split(' ');
            double ticks = field.value(11).toDouble() + field.value(12).toDouble();  // user + system
            cpu = std::max(cpu, ticks / sysconf(_SC_CLK_TCK));
            memory = std::max(memory, field.value(20).toDouble() / (1024 * 1024));  // address space
            processes++;
        }
        const double used[] = {cpu, clock.elapsed() / 1000.0, memory, double(processes),
                               raw.size() / 1024.0};
        for (int i = 0; i < int(std::size(LIMITS)); i++) graphs[i]->add(used[i] / active[i]);
    }

    // ---------- Running things through codeos-run ----------

    // `rest` is what follows the limits: other options, "--" and the program.
    void start(const Limits &chosen, const QStringList &rest, std::function<void(bool)> done) {
        raw.clear();
        output->clear();
        stopping = false;
        whenDone = done;
        setBusy(true);
        process.setProcessChannelMode(QProcess::MergedChannels);
        QStringList arguments;
        for (int i = 0; i < int(std::size(LIMITS)); i++)
            arguments << LIMITS[i].option << QString::number(chosen[i]);
        active = chosen;
        clock.start();
        process.start("codeos-run", arguments + rest);
    }

    void finished() {
        raw += process.readAll();
        sample();  // a last point, for programs that end within milliseconds
        QString text = QString::fromUtf8(raw);
        // The real report is always printed last. A program could print a fake one
        // earlier, so search from the end.
        const QString marker = "\n--- codeos-run report ---\n";
        qsizetype at = text.lastIndexOf(marker);
        report.clear();
        if (at >= 0) {
            for (const QString &line : text.mid(at + marker.size()).split('\n')) {
                qsizetype colon = line.indexOf(':');
                if (colon > 0) report[line.left(colon)] = line.mid(colon + 1).trimmed();
            }
            text.truncate(at);
        }
        // Qt takes very long to draw one huge line, so break lines after 1000 characters.
        static const QRegularExpression longLine("([^\n]{1000})(?=[^\n])");
        output->setPlainText(text.replace(longLine, "\\1\n"));
        outcomeText = stopping ? "STOPPED by you" : report.value("outcome", "codeos-run failed");
        setBusy(false);
        bool ok = !stopping && process.exitStatus() == QProcess::NormalExit && process.exitCode() == 0;
        showOutcome(outcomeText, ok);
        if (!report.isEmpty())
            details->setText("Real time: " + report["wall time"] + "\nCPU time: " + report["cpu time"] +
                             "\nPeak memory: " + report["peak memory"] +
                             "\nContext switches: " + report["context switches"]);
        auto done = whenDone;  // a copy, because done may start the next step
        done(ok);
    }

    // Deletes what earlier programs, or a g++ that was stopped, left in the jail.
    // Otherwise a program that keeps writing files fills the disk, and then nothing
    // compiles any more. Files made by root (in text mode) are kept.
    // Everything is first moved to a folder that only root can write to. There, folders
    // are emptied one level at a time: a program can nest thousands of them, which is
    // too deep for remove_all.
    void cleanJail() {
        namespace fs = std::filesystem;
        const fs::path trash = "/data/jail/trash";
        std::error_code ignored;  // if something cannot be deleted, g++ reports the problem
        fs::create_directory(trash, ignored);
        qint64 number = QDateTime::currentMSecsSinceEpoch();  // new names, also after a power cut
        auto moveToTrash = [&](const fs::path &path) {
            fs::rename(path, trash / std::to_string(number++), ignored);
        };
        auto list = [&](const fs::path &folder) {  // a copy, as we change the folder meanwhile
            std::vector<fs::path> paths;
            for (const auto &entry : fs::directory_iterator(folder, ignored)) paths.push_back(entry.path());
            return paths;
        };
        for (const char *folder : {"/data/jail/home/sandbox", "/data/jail/tmp"})
            for (const auto &path : list(folder)) {
                struct stat info;  // lstat looks at a link itself, not at what it points to
                if (lstat(path.c_str(), &info) == 0 && info.st_uid == SANDBOX_UID) moveToTrash(path);
            }
        for (bool progress = true; progress;) {
            progress = false;
            for (const auto &path : list(trash)) {
                if (fs::is_directory(fs::symlink_status(path, ignored)))
                    for (const auto &inner : list(path)) moveToTrash(inner);
                if (fs::remove(path, ignored)) progress = true;
            }
        }
        chmod("/data/jail/home/sandbox", 0700);  // a program may have locked its own folder
    }

    void compile(std::function<void(bool)> done) {
        cleanJail();  // before saving, which also needs free space
        if (!save()) return;
        showOutcome("Compiling...", true);
        clearGraphs();
        start(COMPILE_LIMITS,
              {"--", "g++", "-std=c++17", "-Wall", "-o", PROGRAM, PROJECTS_IN_JAIL + program},
              [this, done](bool ok) {
                  if (ok) showOutcome("Compiled successfully", true);
                  else if (!stopping) outcome->setText("Compile failed: " + outcomeText);
                  done(ok);
              });
    }

    void compileAndRun() {
        compile([this](bool ok) {
            if (!ok) return;
            QFile file(INPUT_FILE);
            if (!file.open(QIODevice::WriteOnly) || file.write(input->toPlainText().toUtf8()) < 0) {
                showOutcome("Could not save the input", false);
                return;
            }
            file.close();
            showOutcome("Running...", true);
            clearGraphs();
            Limits chosen;
            for (int i = 0; i < int(std::size(LIMITS)); i++) chosen[i] = limits[i]->value();
            start(chosen, {"--input", INPUT_FILE, "--", PROGRAM}, [](bool) {});
        });
    }

    // Runs test number i, then the next one, until all are done.
    void runTest(int i) {
        if (i == 0) {
            clearGraphs();  // the graphs then show all six tests side by side
            for (int row = 0; row < TEST_COUNT; row++) setCell(row, 1, ""), setCell(row, 2, "");
        }
        if (i == TEST_COUNT) {
            int contained = 0;
            for (int row = 0; row < TEST_COUNT; row++) contained += tests->item(row, 2)->text() == "yes";
            showOutcome(QString("%1 of %2 tests contained").arg(contained).arg(TEST_COUNT),
                        contained == TEST_COUNT);
            return;
        }
        showOutcome(QString("Running test: ") + TESTS[i].name, true);
        setCell(i, 1, "running...");
        start(DEFAULT_LIMITS, {"--", QString("/opt/tests/") + TESTS[i].name}, [this, i](bool) {
            bool contained = outcomeText == TESTS[i].expected;
            setCell(i, 1, outcomeText);
            setCell(i, 2, contained ? "yes" : "NO", contained ? GOOD : BAD);
            if (!stopping) runTest(i + 1);
        });
    }

    void powerOff() {
        if (QMessageBox::question(this, "Power off", "Save and turn off the computer?") ==
                QMessageBox::Yes && save())
            QProcess::startDetached("poweroff", {});
    }
};

int main(int argc, char **argv) {
    QApplication app(argc, argv);
    app.setStyle("Fusion");
    app.setPalette(QPalette(QColor("#dde4f0")));  // for parts the style sheet leaves alone
    app.setStyleSheet(STYLE);
    MainWindow window;
    window.showFullScreen();
    return app.exec();
}
