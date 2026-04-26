#include "MainWindow.h"
#include "AztecDecoder.h"

#include <QApplication>
#include <QCheckBox>
#include <QClipboard>
#include <QFile>
#include <QFileDialog>
#include <QFont>
#include <QGroupBox>
#include <QHBoxLayout>
#include <QHeaderView>
#include <QLabel>
#include <QLineEdit>
#include <QMessageBox>
#include <QPlainTextEdit>
#include <QPushButton>
#include <QShortcut>
#include <QSplitter>
#include <QStatusBar>
#include <QTextCursor>
#include <QTextEdit>
#include <QTextStream>
#include <QVBoxLayout>
#include <QWidget>

MainWindow::MainWindow(QWidget* parent) : QMainWindow(parent) {
    setWindowTitle(tr("Dekoder Aztec - Polski Dowod Rejestracyjny"));
    resize(1100, 720);

    auto* central = new QWidget(this);
    auto* root    = new QVBoxLayout(central);
    root->setContentsMargins(12, 12, 12, 12);
    root->setSpacing(10);

    // --- Naglowek ---
    auto* title = new QLabel(tr("Dekoder kodu Aztec z polskiego dowodu rejestracyjnego"));
    QFont tFont = title->font();
    tFont.setPointSize(tFont.pointSize() + 3);
    tFont.setBold(true);
    title->setFont(tFont);
    root->addWidget(title);

    auto* hint = new QLabel(tr(
        "Ustaw kursor w polu ponizej i zeskanuj kod Aztec skanerem 2D (skaner zachowuje sie jak klawiatura). "
        "Mozesz tez wkleic dane recznie i wcisnac \"Dekoduj\" lub Ctrl+Enter."));
    hint->setWordWrap(true);
    root->addWidget(hint);

    // --- Splitter pionowy: input + output ---
    auto* splitter = new QSplitter(Qt::Vertical, central);
    splitter->setChildrenCollapsible(false);

    // Input
    auto* inputGroup = new QGroupBox(tr("Surowe dane ze skanera (Base64)"));
    auto* inputLayout = new QVBoxLayout(inputGroup);
    m_input = new QPlainTextEdit;
    m_input->setPlaceholderText(tr("Tutaj zeskanuj kod Aztec lub wklej dane..."));
    QFont mono("Consolas");
    mono.setStyleHint(QFont::Monospace);
    mono.setPointSize(10);
    m_input->setFont(mono);
    inputLayout->addWidget(m_input);

    auto* inputBtns = new QHBoxLayout;
    m_btnDecode = new QPushButton(tr("Dekoduj  (Ctrl+Enter)"));
    m_btnClear  = new QPushButton(tr("Wyczysc"));
    m_btnLoad   = new QPushButton(tr("Wczytaj z pliku..."));
    auto* autoChk = new QCheckBox(tr("Automatyczne dekodowanie po skanie"));
    autoChk->setChecked(true);
    inputBtns->addWidget(m_btnDecode);
    inputBtns->addWidget(m_btnClear);
    inputBtns->addWidget(m_btnLoad);
    inputBtns->addStretch();
    inputBtns->addWidget(autoChk);
    inputLayout->addLayout(inputBtns);
    splitter->addWidget(inputGroup);

    // Output
    auto* outputGroup  = new QGroupBox(tr("Zdekodowane pola"));
    auto* outputLayout = new QVBoxLayout(outputGroup);
    m_output = new QTextEdit;
    m_output->setReadOnly(true);
    m_output->setFont(mono);
    outputLayout->addWidget(m_output);

    auto* outBtns = new QHBoxLayout;
    m_btnCopy = new QPushButton(tr("Kopiuj wynik"));
    outBtns->addWidget(m_btnCopy);
    outBtns->addStretch();
    outputLayout->addLayout(outBtns);
    splitter->addWidget(outputGroup);

    splitter->setStretchFactor(0, 1);
    splitter->setStretchFactor(1, 2);
    root->addWidget(splitter, 1);

    // --- Status ---
    m_status = new QLabel(tr("Gotowy. Zeskanuj kod Aztec."));
    m_status->setStyleSheet("color: #2e7d32;");
    statusBar()->addWidget(m_status);

    setCentralWidget(central);

    // --- Polaczenia ---
    connect(m_btnDecode, &QPushButton::clicked, this, &MainWindow::onDecode);
    connect(m_btnClear,  &QPushButton::clicked, this, &MainWindow::onClear);
    connect(m_btnCopy,   &QPushButton::clicked, this, &MainWindow::onCopyOutput);
    connect(m_btnLoad,   &QPushButton::clicked, this, &MainWindow::onLoadFromFile);
    connect(autoChk,     &QCheckBox::stateChanged, this, &MainWindow::onAutoDecodeChanged);

    // Skrot Ctrl+Enter / Ctrl+Return
    auto* sc1 = new QShortcut(QKeySequence("Ctrl+Return"), this);
    auto* sc2 = new QShortcut(QKeySequence("Ctrl+Enter"),  this);
    connect(sc1, &QShortcut::activated, this, &MainWindow::onDecode);
    connect(sc2, &QShortcut::activated, this, &MainWindow::onDecode);

    // Auto-dekodowanie po wykryciu zakonczenia skanu (skaner zwykle dodaje Enter/CR/LF).
    // Reagujemy na zmiane tekstu, jesli auto-decode jest wlaczony i tekst zawiera nowa linie.
    connect(m_input, &QPlainTextEdit::textChanged, this, [this, autoChk]() {
        if (!autoChk->isChecked()) return;
        const QString t = m_input->toPlainText();
        if (t.contains('\n') || t.contains('\r')) {
            // Skaner zakonczyl wprowadzanie - dekoduj.
            decodeNow();
        }
    });
}

void MainWindow::onAutoDecodeChanged(int /*state*/) {
    // Sygnal jest obslugiwany przez lambde w konstruktorze (czyta stan z checkboxa).
}

void MainWindow::onDecode() {
    decodeNow();
}

void MainWindow::onClear() {
    m_input->clear();
    m_output->clear();
    appendStatus(tr("Wyczyszczono."), false);
    m_input->setFocus();
}

void MainWindow::onCopyOutput() {
    QApplication::clipboard()->setText(m_output->toPlainText());
    appendStatus(tr("Skopiowano wynik do schowka."), false);
}

void MainWindow::onLoadFromFile() {
    QString fn = QFileDialog::getOpenFileName(this, tr("Wczytaj plik z kodem Aztec"),
                                              QString(), tr("Pliki tekstowe (*.txt);;Wszystkie pliki (*)"));
    if (fn.isEmpty()) return;
    QFile f(fn);
    if (!f.open(QIODevice::ReadOnly | QIODevice::Text)) {
        appendStatus(tr("Nie mozna otworzyc pliku: ") + fn, true);
        return;
    }
    QTextStream ts(&f);
    m_input->setPlainText(ts.readAll());
    decodeNow();
}

void MainWindow::decodeNow() {
    QString raw = m_input->toPlainText().trimmed();
    if (raw.isEmpty()) {
        m_output->clear();
        appendStatus(tr("Brak danych wejsciowych."), true);
        return;
    }

    auto res = aztecdr::decode(raw.toStdString());
    if (!res.ok) {
        m_output->setHtml(QString("<span style='color:#c62828;'><b>Blad:</b> %1</span>")
                              .arg(QString::fromStdString(res.error).toHtmlEscaped()));
        appendStatus(tr("Dekodowanie nieudane."), true);
        return;
    }

    // Zbuduj czytelny output.
    QString html;
    html += "<style>"
            "table { border-collapse: collapse; width: 100%; }"
            "td { padding: 4px 8px; border-bottom: 1px solid #e0e0e0; vertical-align: top; }"
            ".lbl { color: #555; white-space: nowrap; width: 280px; }"
            ".val { color: #111; font-weight: 600; }"
            ".empty { color: #aaa; font-style: italic; }"
            "</style>";
    html += "<table>";
    for (const auto& f : res.fields) {
        QString label = QString::fromStdString(f.label).toHtmlEscaped();
        QString value = QString::fromStdString(f.value).toHtmlEscaped();
        QString cls   = value.isEmpty() || value == "---" ? "empty" : "val";
        if (value.isEmpty()) value = "(puste)";
        html += QString("<tr><td class='lbl'>%1</td><td class='%2'>%3</td></tr>")
                    .arg(label, cls, value);
    }
    html += "</table>";

    m_output->setHtml(html);
    appendStatus(tr("Zdekodowano %1 pol (%2 bajtow danych).")
                     .arg(res.fields.size())
                     .arg(res.raw.size()),
                 false);
}

void MainWindow::appendStatus(const QString& msg, bool error) {
    m_status->setText(msg);
    m_status->setStyleSheet(error ? "color: #c62828; font-weight: 600;"
                                  : "color: #2e7d32;");
}
