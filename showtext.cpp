#include "showtext.h"
#include "ui_showtext.h"
#include <QDesktopServices>
#include <QUrl>
#include <QFile>
#include <QTextStream>

showText::showText(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::showText)
{
    ui->setupUi(this);
    
    // Set search paths so QTextBrowser can find relative HTML links
    ui->textBrowser->setSearchPaths(QStringList() << ":/html");
    
    // Handle link clicks to load HTML files from resources
    connect(ui->textBrowser, &QTextBrowser::anchorClicked, this, [this](const QUrl &url) {
        QString filename = url.toString();
        if (!filename.startsWith("http")) {
            // Try to load from resources
            QFile file(":/html/" + filename);
            if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
                QTextStream in(&file);
                QString content = in.readAll();
                file.close();
                ui->textBrowser->setText(content);
                ui->textBrowser->setSearchPaths(QStringList() << ":/html");
                return;
            }
        }
        // For external URLs, open in default browser
        QDesktopServices::openUrl(url);
    });
}

showText::~showText()
{
    delete ui;
}

void showText::setText(const QString &text)
{
    ui->textBrowser->setText(text);
}

void showText::setDimensions(int xsize, int ysize)
{
    resize(xsize,ysize);
}

void showText::closeEvent(QCloseEvent *event)
{
    // Call the base class implementation (optional)
    QDialog::closeEvent(event);

    // Emit the destroyed signal manually so mainwindow can clear the pointer and know it's been closed
    emit destroyed();
}
