#ifndef MAINWINDOW_H
#define MAINWINDOW_H

#include <nifti1_io.h>
#include <QMainWindow>
#include "niftiimage.h"
#include <QGraphicsScene>
#include <QGraphicsLineItem>
#include "pluginmanager.h"
#include "configdialog.h"
#include "showtext.h"
#include "spectrumview.h"
#include "OrthogonalViews.h"
#include "mwdata.h"
#include <QFileDialog>
#include <QDir>
#include <QDebug>
#include <QSettings>
#include <QProcess>
//handle the drag and drop files
#include <QDragEnterEvent>
#include <QDropEvent>
#include <QMimeData>
#include <QUrl>

#define PROSPA 0
#define NIFTI 1
#define SLIDERLIMIT 1e8

void ApplySmoothing4D(double *pixDim, RealVector4D &data4D, double sigma, int type); //from smoothing.cpp so needs to go in here

QT_BEGIN_NAMESPACE
namespace Ui {
class MainWindow;
}
QT_END_NAMESPACE

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QString &filename, QWidget *parent = nullptr);
    ~MainWindow();

protected:
    void dragEnterEvent(QDragEnterEvent *event) override;
    void dropEvent(QDropEvent *event) override;

private slots:
    void handleFileDrop(QString filename, bool OPENNEW); //handle the drag and drop event from child widgets of mainwindow
    void onPluginLogMessage(const QString& message);  // Slot to receive log messages from the PluginManager and update the plugin output window in real-time

    void on_actionLoad_NIfTI_triggered();
    void showImages();
    void on_configMenu_triggered();

    void on_actionLoad_Prospa_triggered();

    void on_slider1_valueChanged(int value);

    void on_slider2_valueChanged(int value);

    void on_slider3_valueChanged(int value);

    void activateWidgets(bool x);
    void initializeWidgets(int nx, int ny, int nz);
    void setLabels();

    void on_actionFull_Parameters_triggered();

    void on_actionView_Labels_triggered();

    void on_actionNew_instance_triggered();

    void on_actionAbout_triggered();

    void on_actionSave_nii_triggered();

    void on_tloc_valueChanged(int t);

    void on_actionShow_k_space_triggered();

    void on_readProfile_clicked();

    void on_phase1Profile_clicked();

    void on_phase2Profile_clicked();

    void on_volumeProfile_clicked();

    void on_wrapReset_clicked();

    void smoothingUpdate();

    void on_smoothFactorEdit_returnPressed();

    void on_cbSmoothType_currentIndexChanged(int index);

    void on_actionShow_oversampling_triggered();

    void on_actionCISCView_Manual_triggered();

    void on_phase1Slider_valueChanged(int value);

    void on_phase2Slider_valueChanged(int value);

    void on_actionShow_Magnitude_triggered();

    void on_actionShow_Phase_triggered();

    void on_refreshButton_clicked();

    void on_actionView_Crosshairs_triggered();

    void on_actionRunPlugin_triggered();

    void on_actionShow_plugin_output_triggered();

    void updateDisplayMinMax();

    void updateDisplaySliders(double min, double max);

    void on_sl_displayCentre_valueChanged(int value);

    void on_sl_displayWindow_valueChanged(int value);

    void on_minEdit_returnPressed();

    void on_maxEdit_returnPressed();


private:
    Ui::MainWindow *ui;
    NiftiImage *nii=nullptr; //define here so it is a member variable and usable anywhere in MainWindow
    MWdata *dataMW=nullptr;
    OrthogonalViews *orthViews=nullptr;
    configDialog *configDialogWindow = nullptr;  // Initialize to nullptr
    showText *showTextWindow = nullptr;
    showText *showHelpInfo = nullptr;
    showText *showManualInfo = nullptr;
    showText *pluginOutputWindow = nullptr;
    spectrumView *readProfileUI = nullptr;
    spectrumView *phase1ProfileUI = nullptr;
    spectrumView *phase2ProfileUI = nullptr;
    spectrumView *volumeProfileUI = nullptr;
    QVector<QString> axisDirection;
    bool dataLoaded=false;
    bool isProcessing=false;
    bool TRIM=true; //whether to trim oversampling by default
    QString m_lastDirectory, m_pythonDir, m_pluginDir; //the settings to remember
    double m_MaxPluginMemoryGB;
    QString pluginOutputLog; //a string to hold the plugin output log
    int m_pluginTimeout;
    QSettings *settings;
    QString fullParameterFile = nullptr;
    QLabel *statusMessage;
    double imageDisplayMin, imageDisplayMax;
    double phaseDisplayMin, phaseDisplayMax;
    double kspaceDisplayMin, kspaceDisplayMax;
    int imageSource;
    int tloc=0; //the time volume number

    void resizeEvent(QResizeEvent *event) override;
    QString getVersion();
    QString getCompileDate();
    void convert_prospa_to_nii(MWdata *exportdata3d, NiftiImage *exportnii);
    void on_cbLabels_stateChanged(int arg1);
    void handleProfiles(spectrumView *ProfileUI, QPushButton *button, int dim);
    void implementData(QString &dataFile);
    void cleanImageObjects();
    void loadProspaData(QString &filename);
    void loadNIfTIData(QString &filename);
    void autoFileLoad(QString filename);
    void updatePixelValue();
    
    double imagePixelRange;
    double kspacePixelRange;
    double phasePixelRange;
    int imageWindow, phaseWindow, kspaceWindow;
    int imageCentre, phaseCentre, kspaceCentre;
    
};
#endif // MAINWINDOW_H
