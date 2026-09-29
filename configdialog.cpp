#include "configdialog.h"
#include "ui_configdialog.h"
#include <QDir>
#include <QFileDialog>


configDialog::configDialog(QSettings *settings, QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::configDialog)
    , m_settings(settings)
{
    ui->setupUi(this);
    m_settings = settings;
    loadSettings();
}

configDialog::~configDialog()
{
    delete ui;
}

void configDialog::loadSettings()
{
    // Load settings from QSettings
    ui->cbFlipSI->setChecked(m_settings->value("flipIS", false).toBool());
    ui->cbFlipAP->setChecked(m_settings->value("flipPA", false).toBool());
    ui->cbFlipLR->setChecked(m_settings->value("flipRL", false).toBool());

    ui->pythonDirLineEdit->setText(m_settings->value("pythonDir", "not set").toString());
    ui->pluginDirLineEdit->setText(m_settings->value("pluginDir", "not set").toString());

    ui->sbMaxPluginMemory->setValue(m_settings->value("MaxPluginMemory", 6.0).toDouble());
    ui->sbPluginTimeout->setValue(m_settings->value("PluginTimeout", 300).toInt());
}

void configDialog::saveSettings()
{
    // Save settings to QSettings
    m_settings->setValue("flipIS",ui->cbFlipSI->isChecked());
    m_settings->setValue("flipPA",ui->cbFlipAP->isChecked());
    m_settings->setValue("flipRL",ui->cbFlipLR->isChecked());

    m_settings->setValue("pythonDir", ui->pythonDirLineEdit->text());
    m_settings->setValue("pluginDir", ui->pluginDirLineEdit->text());

    m_settings->setValue("MaxPluginMemory", ui->sbMaxPluginMemory->value());
    m_settings->setValue("PluginTimeout",ui->sbPluginTimeout->value());
}

void configDialog::on_buttonBox_accepted()
{
    // User pressed OK, save settings and close window
    saveSettings();
    accept();
}


void configDialog::on_buttonBox_rejected()
{
    //User pressed cancel, close window without saving
    reject();
}

void configDialog::on_pbBrowsePy_clicked()
{
    QString curDirectory = QDir::currentPath();
    QString filename = QFileDialog::getOpenFileName(
        this,
        tr("Locate python interpreter"),
        curDirectory,  // Set the initial directory to the current working directory
        tr("Python Interpreter (python*);;All Files (*)")
        );

    //check if cancel is pressed
    if (!filename.isEmpty()) {
        ui->pythonDirLineEdit->setText(filename);
    }
}


void configDialog::on_pbBrowsePlugin_clicked()
{
    QString curDirectory = QDir::currentPath();
    QString filename = QFileDialog::getExistingDirectory(
        this,
        tr("Locate Plugin Directory"),
        curDirectory  // Set the initial directory to the current working directory
        );

    //check if cancel is pressed
    if (!filename.isEmpty()) {
        ui->pluginDirLineEdit->setText(filename);
    }
}

