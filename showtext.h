#ifndef SHOWTEXT_H
#define SHOWTEXT_H

#include <QDialog>

namespace Ui {
class showText;
}

class showText : public QDialog
{
    Q_OBJECT

public:
    explicit showText(QWidget *parent = nullptr);
    ~showText();

    void setText(const QString &text);
    void setDimensions(int xsize, int ysize);

private:
    Ui::showText *ui;

protected:
    void closeEvent(QCloseEvent *event) override;  //this is the 'X' button at the top of the window. we need to emit a destroy signal for mainwindow to know
};

#endif // SHOWTEXT_H
