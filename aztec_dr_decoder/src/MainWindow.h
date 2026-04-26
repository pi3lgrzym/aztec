#pragma once

#include <QMainWindow>

class QPlainTextEdit;
class QTextEdit;
class QPushButton;
class QLabel;
class QLineEdit;

class MainWindow : public QMainWindow {
    Q_OBJECT

public:
    explicit MainWindow(QWidget* parent = nullptr);

private slots:
    void onDecode();
    void onClear();
    void onCopyOutput();
    void onLoadFromFile();
    void onAutoDecodeChanged(int state);

private:
    void decodeNow();
    void appendStatus(const QString& msg, bool error = false);

    QPlainTextEdit* m_input = nullptr;
    QTextEdit*      m_output = nullptr;
    QPushButton*    m_btnDecode = nullptr;
    QPushButton*    m_btnClear = nullptr;
    QPushButton*    m_btnCopy = nullptr;
    QPushButton*    m_btnLoad = nullptr;
    QLabel*         m_status = nullptr;
};
