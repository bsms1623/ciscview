#ifndef CONFIGDIALOG_H
#define CONFIGDIALOG_H

#include <QDialog>
#include <QSettings>

namespace Ui {
class configDialog;
}

class configDialog : public QDialog
{
    Q_OBJECT

public:
    explicit configDialog(QSettings *settings, QWidget *parent = nullptr);
    ~configDialog();

private slots:
    void on_buttonBox_accepted();

    void on_buttonBox_rejected();

    void on_pbBrowsePy_clicked();

    void on_pbBrowsePlugin_clicked();

private:
    Ui::configDialog *ui;
    QSettings *m_settings;

    void loadSettings();
    void saveSettings();
};

#endif // CONFIGDIALOG_H
