#include "mainwindow.h"
#include "ui_mainwindow.h"

MainWindow::MainWindow(QString &filename, QWidget *parent)
    : QMainWindow(parent)
    , ui(new Ui::MainWindow)
{
    ui->setupUi(this);

    //we need to flip X,Y,Z graphicsView up/down to fix origin
    ui->graphicsView1->scale(1,-1); ui->graphicsView2->scale(1,-1); ui->graphicsView3->scale(1,-1);

    //hide the image labels to begin with
    ui->actionView_Labels->setEnabled(false); //disable the hide labels checkbox
    ui->actionView_Labels->setChecked(false);
    ui->actionView_Crosshairs->setEnabled(false); //disable the crosshair checkbox
    ui->actionView_Crosshairs->setChecked(false);
    on_cbLabels_stateChanged(false); //hide the labels

    //add the QLabel to the statusbar
    statusMessage = new QLabel;
    ui->statusbar->addWidget(statusMessage);

    settings = new QSettings("CISC", "ciscview"); //define the settings to use

    showTextWindow = nullptr; //creates a pointer to the info window - but null for now
    showHelpInfo = nullptr; //creates a pointer to the Help version windows
    showManualInfo = nullptr;
    readProfileUI=nullptr;

    //create the settings object
    settings = new QSettings("CISC", "ciscview"); //define the settings to use

    //-----read in the settings (and create defaults if null)
    m_lastDirectory = settings->value("lastDirectory", QDir::currentPath()).toString();
    m_pythonDir = settings->value("pythonDir", "not set").toString();
    m_pluginDir = settings->value("pluginDir", "not set").toString();
    m_MaxPluginMemoryGB = settings->value("MaxPluginMemory", 6.0).toDouble(); //default to 6GB if not set
    m_pluginTimeout = settings->value("PluginTimeout", 300).toInt(); //default to 300s if not set

    //load relevant filename given at command line
    if (!filename.isEmpty()){
        autoFileLoad(filename);
    }

    //allow drag and drop of files into this window
    setAcceptDrops(true);
}

MainWindow::~MainWindow()
{
    //---- save settings before exit
    settings->setValue("lastDirectory", m_lastDirectory);

    delete ui;
    if (showTextWindow) delete showTextWindow;
    if (showHelpInfo) delete showHelpInfo;
    if (showManualInfo) delete showManualInfo;
    delete nii;  // Delete the NiftiImage object
    delete orthViews;
    delete dataMW;
}

//accept a drag event if it contains a filename
void MainWindow::dragEnterEvent(QDragEnterEvent *event) {
    if (event->mimeData()->hasUrls()) {
        event->acceptProposedAction();
    }
}

void MainWindow::dropEvent(QDropEvent *event) {
    if (event->mimeData()->hasUrls()) {
        QList<QUrl> urlList = event->mimeData()->urls();
        if (!urlList.isEmpty()) {
            QString filename = urlList.first().toLocalFile();
            if (event->modifiers() & Qt::ShiftModifier) {
                handleFileDrop(filename,true);
            } else {
                // load the image here if
                handleFileDrop(filename,false);
            }
        }
    }
}


void MainWindow::handleFileDrop(QString filename, bool OPENNEW) {
    if (OPENNEW) {
        //open a new window and load in the file
        //may take a while so set the wait cursor
        QApplication::setOverrideCursor(Qt::WaitCursor);

        QProcess::startDetached(qApp->applicationFilePath(), QStringList() << filename);

        //set the cursor back to normal
        QApplication::restoreOverrideCursor();
    } else {
        autoFileLoad(filename);
    }
}


void MainWindow::resizeEvent(QResizeEvent *event) //this is a internal signal that is sent out whenever the window is resized.
{
    QMainWindow::resizeEvent(event);
    if (dataLoaded==true) {
        showImages();
    }
}

void MainWindow::autoFileLoad( QString filename) {
    //may take a while so set the wait cursor
    QApplication::setOverrideCursor(Qt::WaitCursor);

    if (filename.endsWith(".3d") || filename.endsWith(".4d")) {
        loadProspaData(filename);
    }
    else if (filename.endsWith(".nii") || filename.endsWith(".nii.gz")) {
        loadNIfTIData(filename);
    }
    else {
        QMessageBox::critical(nullptr,"Not an image file!","Load a Prospa .3d or .4d file or a NIfTI file!");
    }
    //set the cursor back to normal
    QApplication::restoreOverrideCursor();
}

void MainWindow::updatePixelValue()
{
    int read=ui->xloc->value();
    int phase1=ui->yloc->value();
    int phase2=ui->zloc->value();
    if (ui->actionShow_Magnitude->isChecked()==true) {
        // Use the magnitude image data
        double pixval = dataMW->magnitudeImage[read][phase1][phase2];
        ui->label_pixval->setText(QString::number(pixval,'g',6));
    } else if (ui->actionShow_Phase->isChecked() == true) {
        // Use the phase image data
        double pixval = dataMW->phaseImage[read][phase1][phase2];
        ui->label_pixval->setText(QString::number(pixval,'g',6));
    }
     else if (ui->actionShow_k_space->isChecked() == true) {
        // Use the k-space image data
        double pixval = dataMW->magnitudeKspace[read][phase1][phase2];
        ui->label_pixval->setText(QString::number(pixval,'g',6));
    }
    else {
        ui->label_pixval->setText("-");
    }
}

void MainWindow::updateDisplayMinMax()
{
    double pixelRange, pixelMin, pixelMax;
    double grad, midpoint, centreValue;
    double windowValue = double(ui->sl_displayWindow->value())/(SLIDERLIMIT/2); //convert from slider int value to a multiplier for the windowing
    double centreSliderValue = double(ui->sl_displayCentre->value());
    double windowMultiplier = 1.0; // You can adjust this multiplier to control the sensitivity of the windowing
    double *min ,*max;

    //update the min max values for the current selected image type
    if (ui->actionShow_Magnitude->isChecked()==true) {
        pixelRange =imagePixelRange;
        pixelMin = dataMW->imageMinValue;
        pixelMax = dataMW->imageMaxValue;
        min=&imageDisplayMin;
        max=&imageDisplayMax;
    }
    if (ui->actionShow_Phase->isChecked()==true) {
        pixelRange =phasePixelRange;
        pixelMin = -3.1415;
        pixelMax = 3.1415;
        min=&phaseDisplayMin;
        max=&phaseDisplayMax;
    }
     if (ui->actionShow_k_space->isChecked()==true) {
        pixelRange =kspacePixelRange;
        pixelMin = 0;
        pixelMax = log(dataMW->imageMaxValue);
        min=&kspaceDisplayMin;
        max=&kspaceDisplayMax;
    }

    //calculate the new min and max values
    grad=pixelRange/(2*SLIDERLIMIT);
    midpoint=(pixelMin+pixelMax)/2.0;
    centreValue = midpoint + centreSliderValue * grad;

    *min = centreValue - (pixelRange/2.0 * windowValue * windowMultiplier);
    *max = centreValue + (pixelRange/2.0 * windowValue * windowMultiplier);

    ui->minEdit->setText(QString::number(*min,'f',3));
    ui->maxEdit->setText(QString::number(*max,'f',3));
}

void MainWindow::on_actionLoad_NIfTI_triggered()
{
    QString filename = QFileDialog::getOpenFileName(
        this,
        tr("Open NIfTI Image"),
        m_lastDirectory,  // Set the initial directory to the current working directory
        tr("NIfTI Images (*.nii *.nii.gz);;All Files (*)")
        );

    //check a filename has been selected
    if (!filename.isEmpty()) {
        //may take a while so set the wait cursor
        QApplication::setOverrideCursor(Qt::WaitCursor);

        loadNIfTIData(filename);

        //set the cursor back to normal
        QApplication::restoreOverrideCursor();
    }
}

void MainWindow::on_actionLoad_Prospa_triggered()
{
    QString filename = QFileDialog::getOpenFileName(
        this,
        tr("Open PROSPA Image"),
        m_lastDirectory,  // Set the initial directory to the current working directory
        tr("Prospa Images (*.3d *.4d);;All Files (*)")
        );

    //check if cancel is pressed
    if (!filename.isEmpty()) {
        //may take a while so set the wait cursor
        QApplication::setOverrideCursor(Qt::WaitCursor);

        loadProspaData(filename);

        //set the cursor back to normal
        QApplication::restoreOverrideCursor();
    }
}

void MainWindow::loadNIfTIData(QString &filename) {

    fullParameterFile = nullptr; //in case the previous dataset was Prospa
    QFileInfo fileInfo(filename);

    //check relevant file exist
    if (!QFile::exists(filename)) {
        QMessageBox::critical(nullptr,"No usable data available!","The requested NIfTI file does not exist!");
        return;
    }

    m_lastDirectory = fileInfo.absoluteDir().absolutePath();  //save the full dirname

    //delete any image data that might be left from another load
    cleanImageObjects();

    // Construct new nii and orthViews objects
    nii= new NiftiImage();
    orthViews = new OrthogonalViews;
    orthViews->setViews(ui->graphicsView1, ui->graphicsView2, ui->graphicsView3);

    //load in the nii file
    nii->loadImage(filename);

    //not convert nii parameters into dataMW format
    dataMW = new MWdata();

    //get the axes directions
    dataMW->axisDirection = nii->axisDirection;

    //set display limits
    dataMW->imageMaxValue=nii->getMaxValue();
    dataMW->imageMinValue=nii->getMinValue();

    //copy image dimensions
    dataMW->dRead=nii->img->dx; dataMW->dPhase1=nii->img->dy; dataMW->dPhase2=nii->img->dz;
    dataMW->nrPntsRecon=dataMW->nrPnts=nii->img->nx; dataMW->nPhase1=nii->img->ny; dataMW->nPhase2=nii->img->nz;
    if (nii->img->dim[0]==3) {
        dataMW->tDim=1;
    } else {
        dataMW->tDim=nii->img->nt;
    }

    //copy pixel data
    dataMW->magnitudeImage4D=nii->pixelData;

    //get the first timepoint
    dataMW->set3Dvolume(0);

    imageSource=NIFTI;

    implementData(filename);

    //at the moment we can't do the following on nii data:
    ui->smoothingGroupBox->setVisible(false);
    ui->actionShow_k_space->setEnabled(false);
    ui->actionShow_k_space->setVisible(false); //only relevant to Prospa data
    ui->actionSave_nii->setEnabled(false); //save nii only makes sense if loading Prospa data

    //show wrapping and smoothing on image data
    ui->wrapGroupBox->setVisible(true);
    //ui->smoothingGroupBox->setVisible(true);

    //now we've taken all we need from the nii object we can safely delete it
    if (nii) {
        delete nii;
        nii = nullptr;  // Set to nullptr to avoid dangling pointer
    }
}

void MainWindow::loadProspaData(QString &filename) {

    QFileInfo fileInfo(filename);

    //define relevant filenames
    QString parameterFile = fileInfo.absolutePath()+QDir::separator()+"acqu.par";
    QString trajectoryFile = fileInfo.absolutePath()+QDir::separator()+"trajectory.2d";
    if (filename.endsWith(".3d")) fullParameterFile = fileInfo.absolutePath()+QDir::separator()+"fullPar.par";
    if (filename.endsWith(".4d")) fullParameterFile = fileInfo.absolutePath()+QDir::separator()+"acqu.par";

    //check relevant files exist
    if (!QFile::exists(filename) || !QFile::exists(parameterFile) || !QFile::exists(trajectoryFile)) {
        QMessageBox::critical(nullptr,"No usable data available!","Check data file, parameter file and trajectory files exist!");
        return;
    }

    m_lastDirectory = fileInfo.absoluteDir().absolutePath();  //save the full dirname (love you daddy-william)

    FlipSettings flipSettings {
        settings->value("flipIS", false).toBool(),
        settings->value("flipPA", false).toBool(),
        settings->value("flipRL", false).toBool()
    };

    //make sure no other image data is present
    cleanImageObjects();

    // Construct new nii and orthViews objects
    orthViews = new OrthogonalViews;
    orthViews->setViews(ui->graphicsView1, ui->graphicsView2, ui->graphicsView3);

    dataMW = new MWdata();

    //Load in the data
    dataMW->loadData4D(parameterFile,filename,trajectoryFile,flipSettings);

    //Enable ui features for Prospa data
    ui->actionSave_nii->setEnabled(true); //allow users to save prospa images as nii
    ui->smoothingGroupBox->setVisible(true);
    ui->cbSmoothing->setEnabled(true);
    ui->actionShow_k_space->setEnabled(true);
    ui->actionShow_k_space->setChecked(false);
    if (dataMW->overSampling=="yes") ui->actionShow_oversampling->setEnabled(true);

    //show wrapping and smoothing on image data
    ui->wrapGroupBox->setVisible(true);
    ui->smoothingGroupBox->setVisible(true);

    imageSource=PROSPA;

    implementData(filename);

}

void MainWindow::cleanImageObjects() {
    //if we're replacing another image delete the old viewers
    if (orthViews) {
        delete orthViews;
        orthViews = nullptr;  // Set to nullptr to avoid dangling pointer
    }
    if (dataMW) { //if previous prospa data is around then delete it
        delete dataMW;
        dataMW=nullptr;
        if (readProfileUI!=nullptr) {
            readProfileUI->close();
            readProfileUI=nullptr;
        }
        if (phase1ProfileUI!=nullptr) {
            phase1ProfileUI->close();
            phase1ProfileUI=nullptr;
        }
        if (phase2ProfileUI!=nullptr) {
            phase2ProfileUI->close();
            phase2ProfileUI=nullptr;
        }
        if (volumeProfileUI!=nullptr) {
            volumeProfileUI->close();
            volumeProfileUI=nullptr;
        }
    }
    if (nii) { //if previous nii data is around then delete it
        delete nii;
        nii = nullptr;  // Set to nullptr to avoid dangling pointer
    }
    dataLoaded=false;
}

void MainWindow::implementData(QString &dataFile) {
    //check we have data
    if (dataMW->magnitudeImage.isEmpty()) {
        //the magnitude image wasn't created.
        //disable the widgets
        activateWidgets(false);
        return;
    }

    //hide the image labels to begin with
    ui->actionView_Labels->setEnabled(true); //enable the hide labels checkbox
    ui->actionView_Labels->setChecked(true);
    ui->actionView_Crosshairs->setEnabled(true); //enable the crosshair checkbox
    ui->actionView_Crosshairs->setChecked(true);
    on_cbLabels_stateChanged(false); //hide the labels
    ui->actionShow_k_space->setChecked(false);
    ui->cbSmoothing->setChecked(false);
    //enable the phase wrapping
    ui->phase1Slider->setEnabled(true);
    ui->phase2Slider->setEnabled(true);
    ui->phase1Slider->setValue(0);
    ui->phase2Slider->setValue(0);
    ui->lphase1wrap->setText("Phase 1 (0)");
    ui->lphase2wrap->setText("Phase 2 (0)");
    //enable the profile buttons
    ui->readProfile->setEnabled(true);
    ui->phase1Profile->setEnabled(true);
    ui->phase2Profile->setEnabled(true);
    ui->volumeProfile->setEnabled(true);

    //set view to Magnitude
    ui->actionShow_Magnitude->setChecked(true);
    ui->actionShow_Magnitude->setEnabled(false);
    ui->actionShow_Phase->setChecked(false);
    ui->actionShow_Phase->setEnabled(true);

    //set the display limits
    imageDisplayMax=dataMW->imageMaxValue;
    imageDisplayMin=dataMW->imageMinValue;
    phaseDisplayMin=-3.1415;
    phaseDisplayMax=3.1415;
    kspaceDisplayMax=log(imageDisplayMax);
    kspaceDisplayMin=0;

    //set the data ranges for magnitude, k-space and phase images
    imagePixelRange = imageDisplayMax-imageDisplayMin;
    kspacePixelRange = kspaceDisplayMax-kspaceDisplayMin;
    phasePixelRange = phaseDisplayMax-phaseDisplayMin;

    //set the display window and centre sliders
    //set the ranges
    ui->sl_displayCentre->setRange(-SLIDERLIMIT,SLIDERLIMIT);
    ui->sl_displayWindow->setRange(0,SLIDERLIMIT); //needs to be int - divide by SLIDERLIMIT elsewhere to get multiplier for window
    //set the defaults
    ui->sl_displayWindow->setValue(SLIDERLIMIT/2);
    ui->sl_displayCentre->setValue(0);
    imageWindow = SLIDERLIMIT/2;
    imageCentre = 0;
    phaseWindow = SLIDERLIMIT/2;
    phaseCentre = 0;
    kspaceWindow = SLIDERLIMIT/2;
    kspaceCentre = 0;

    //prepare the OrthogonalViews object
    orthViews->setPixelDims(dataMW->dRead, dataMW->dPhase1, dataMW->dPhase2);
    orthViews->set3DArray(dataMW->magnitudeImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);
    orthViews->setDisplayLimits(imageDisplayMin,imageDisplayMax);

    //set tooltips
    double sigma=ui->smoothFactorEdit->text().toDouble();
    QString toolTip="FWHH(mm): "+QString::number(dataMW->dRead*sigma*2.4)+"x"+  //factor 2.4 to convert Gaussian sigma to FWHH
                      QString::number(dataMW->dPhase1*sigma*2.4)+"x"+
                      QString::number(dataMW->dPhase2*sigma*2.4);
    ui->smoothFactorEdit->setToolTip(toolTip);
    ui->labelSigma->setToolTip(toolTip);

    //set up the signal slot for the image click
    connect(orthViews, &OrthogonalViews::pixelClicked, this, [this](int id, int x, int y) {
        if (isProcessing==true) {
            //block this call - haven't finshed dealing with the last yet!
            return;
        }

        isProcessing=true;

        if (id == 1) { // Pane 1, left most.
            if (x!=ui->yloc->value() || y!=ui->zloc->value()) {
                ui->yloc->setValue(x);
                ui->slider2->setValue(x);
                ui->zloc->setValue(y);
                ui->slider3->setValue(y);
                showImages();
            }
        } else if (id == 2) { // Pane 2, middle.
            if (x!=ui->xloc->value() || y!=ui->zloc->value()) {
                ui->xloc->setValue(x);
                ui->slider1->setValue(x);
                ui->zloc->setValue(y);
                ui->slider3->setValue(y);
                showImages();
            }
        } else if (id == 3) { // Pane 3, right.
            if (x!=ui->xloc->value() || y!=ui->yloc->value()) {
                ui->xloc->setValue(x);
                ui->slider1->setValue(x);
                ui->yloc->setValue(y);
                ui->slider2->setValue(y);
                showImages();
            }
        }
        isProcessing=false;
    });


    //enable the widgets
    activateWidgets(true);
    ui->actionShow_k_space->setVisible(true); //only relevant to prospa

    //intialize widgets with settings
    initializeWidgets(dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);

    //set range of time dimension spinner
    ui->tloc->setRange(0,dataMW->tDim-1);
    ui->tloc->setEnabled(true);

    orthViews->addLines(true);
    dataLoaded=true; //otherwise setting the xloc will trigger showImages when orthViews is not ready
    statusMessage->setText("filename: "+dataFile);
    setLabels(); //labels needs to come before showImages otherwise the size gets mixed up
    showImages();

}

void MainWindow::showImages() {
    if (dataLoaded && orthViews != nullptr) {

        double min=ui->minEdit->text().toDouble(); //initialize with some value
        double max=ui->maxEdit->text().toDouble();

        // //set the min/max values depending on image type
        // if (ui->actionShow_Magnitude->isChecked()==true) {
        //     min=imageDisplayMin;
        //     max=imageDisplayMax;
        // }
        // if (ui->actionShow_Phase->isChecked()==true) {
        //     min=phaseDisplayMin;
        //     max=phaseDisplayMax;
        // }
        // if (ui->actionShow_k_space->isChecked()==true) {
        //     min=kspaceDisplayMin;
        //     max=kspaceDisplayMax;
        // }


        if (min != orthViews->displayMin || max != orthViews->displayMax)
            orthViews->setDisplayLimits(min,max);
        orthViews->showViews(ui->xloc->value(),ui->yloc->value(),ui->zloc->value());

        //update the pixval on screen
        updatePixelValue();

        //update any profile window that's open
        if (readProfileUI!=nullptr) on_readProfile_clicked();
        if (phase1ProfileUI!=nullptr) on_phase1Profile_clicked();
        if (phase2ProfileUI!=nullptr) on_phase2Profile_clicked();
        if (volumeProfileUI!=nullptr) on_volumeProfile_clicked();

    }
}

void MainWindow::on_configMenu_triggered()
{
    configDialogWindow = new configDialog(settings, this); //Creates a configDialog that takes settings

    int buttonClick = configDialogWindow->exec();  // Note the lowercase 'c'

    if (buttonClick == QDialog::Accepted) {
        // User clicked OK, apply settings
        settings->sync(); // Save settings immediately
        //update global vars
        m_lastDirectory = settings->value("lastDirectory", QDir::currentPath()).toString();
        m_pythonDir = settings->value("pythonDir", "not set").toString();
        m_pluginDir = settings->value("pluginDir", "not set").toString();
        m_MaxPluginMemoryGB = settings->value("MaxPluginMemory", 6.0).toDouble(); //default to 6GB if not set
        qDebug() << "Settings updated: " << m_lastDirectory << m_pythonDir << m_pluginDir;
    }
    delete configDialogWindow;  // Clean up
}

void MainWindow::on_slider1_valueChanged(int value)
{
    ui->xloc->setValue(value);
    showImages();
}

void MainWindow::on_slider2_valueChanged(int value)
{
    ui->yloc->setValue(value);
    showImages();
}

void MainWindow::on_slider3_valueChanged(int value)
{
    ui->zloc->setValue(value);
    showImages();
}

void MainWindow::activateWidgets(bool x) {
    //either activates or deactivates the UI widgets
    ui->xloc->setEnabled(x); ui->yloc->setEnabled(x); ui->zloc->setEnabled(x);
    ui->slider1->setEnabled(x); ui->slider2->setEnabled(x); ui->slider3->setEnabled(x);
    ui->refreshButton->setEnabled(x);
}

void MainWindow::initializeWidgets(int nx, int ny, int nz) {

    double min=0; //initialize with some value
    double max=1;

    //set the min/max values depending on image type
    if (ui->actionShow_Magnitude->isChecked()==true) {
        min=imageDisplayMin;
        max=imageDisplayMax;
    }
    if (ui->actionShow_Phase->isChecked()==true) {
        min=phaseDisplayMin;
        max=phaseDisplayMax;
    }
    if (ui->actionShow_k_space->isChecked()==true) {
        min=kspaceDisplayMin;
        max=kspaceDisplayMax;
    }

    ui->minEdit->setText(QString::number(min,'f',3));
    ui->maxEdit->setText(QString::number(max,'f',3));

    updateDisplaySliders(min,max); //set the display sliders to match the current image type and limits

    //set min max of slice spinBoxes
    ui->xloc->setMinimum(0); ui->xloc->setMaximum(nx-1);
    ui->yloc->setMinimum(0); ui->yloc->setMaximum(ny-1);
    ui->zloc->setMinimum(0); ui->zloc->setMaximum(nz-1);

    //set initial slice values to mid-slice
    ui->xloc->setValue(qRound(nx/2.0));
    ui->yloc->setValue(qRound(ny/2.0));
    ui->zloc->setValue(qRound(nz/2.0));

    //set min max of sliders
    ui->slider1->setMinimum(0); ui->slider1->setMaximum(nx-1);
    ui->slider2->setMinimum(0); ui->slider2->setMaximum(ny-1);
    ui->slider3->setMinimum(0); ui->slider3->setMaximum(nz-1);

    //set initial slider position
    ui->slider1->setValue(qRound(nx/2.0));
    ui->slider2->setValue(qRound(ny/2.0));
    ui->slider3->setValue(qRound(nz/2.0));

    //set initial wrap slider positions and range
    ui->phase1Slider->setRange(qFloor(-ny/2.0),qFloor(-1+ny/2.0));
    ui->phase2Slider->setRange(qFloor(-nz/2.0),qFloor(-1+nz/2.0));

    //deselect all profile buttons
    ui->readProfile->setChecked(false);
    ui->phase1Profile->setChecked(false);
    ui->phase2Profile->setChecked(false);
    ui->volumeProfile->setChecked(false);
    if (dataMW->overSampling=="yes") {
        ui->actionShow_oversampling->setVisible(true);
    } else {
        ui->actionShow_oversampling->setVisible(false);
    }
}


void MainWindow::setLabels() {
    //axisDirection - 1st index is axis 0,1,2=x,y,z
    //Second index is the character 1st or 2nd char of "LR" or "IS" or "PA".

    //plane X has y-across and z-up
    ui->labelXLeft->setText(QString(dataMW->axisDirection[1][0]));
    ui->labelXRight->setText(QString(dataMW->axisDirection[1][1]));
    ui->labelXTop->setText(QString(dataMW->axisDirection[2][1]));
    ui->labelXBottom->setText(QString(dataMW->axisDirection[2][0]));

    //plane Y has x-across and z-up
    ui->labelYLeft->setText(QString(dataMW->axisDirection[0][0]));
    ui->labelYRight->setText(QString(dataMW->axisDirection[0][1]));
    ui->labelYTop->setText(QString(dataMW->axisDirection[2][1]));
    ui->labelYBottom->setText(QString(dataMW->axisDirection[2][0]));

    //plane Z has x-across and y-up
    ui->labelZLeft->setText(QString(dataMW->axisDirection[0][0]));
    ui->labelZRight->setText(QString(dataMW->axisDirection[0][1]));
    ui->labelZTop->setText(QString(dataMW->axisDirection[1][1]));
    ui->labelZBottom->setText(QString(dataMW->axisDirection[1][0]));

    //now make the labels visible
    ui->labelXLeft->setVisible(true);ui->labelXRight->setVisible(true);ui->labelXTop->setVisible(true);ui->labelXBottom->setVisible(true);
    ui->labelYLeft->setVisible(true);ui->labelYRight->setVisible(true);ui->labelYTop->setVisible(true);ui->labelYBottom->setVisible(true);
    ui->labelZLeft->setVisible(true);ui->labelZRight->setVisible(true);ui->labelZTop->setVisible(true);ui->labelZBottom->setVisible(true);
    ui->actionView_Labels->setEnabled(true);
    ui->actionView_Labels->setChecked(true);
}

void MainWindow::on_cbLabels_stateChanged(int arg1)
{
    ui->labelXLeft->setVisible(arg1);ui->labelXRight->setVisible(arg1);ui->labelXTop->setVisible(arg1);ui->labelXBottom->setVisible(arg1);
    ui->labelYLeft->setVisible(arg1);ui->labelYRight->setVisible(arg1);ui->labelYTop->setVisible(arg1);ui->labelYBottom->setVisible(arg1);
    ui->labelZLeft->setVisible(arg1);ui->labelZRight->setVisible(arg1);ui->labelZTop->setVisible(arg1);ui->labelZBottom->setVisible(arg1);
}

void MainWindow::on_actionFull_Parameters_triggered()
{
    QFile file(fullParameterFile);
    QString content;

    if (!dataMW) {
        content = "This information is only available with Prospa data.";
    } else {

        if (file.open(QIODevice::ReadOnly | QIODevice::Text)) {
            QTextStream in(&file);
            content = in.readAll();
            file.close();
        } else {
            content = "Cannot find fullPar.par";
        }
    }

    if (!showTextWindow) {
        showTextWindow = new showText(this);
        showTextWindow->setText(content);
        showTextWindow->setWindowTitle("Full Parameters");
        showTextWindow->setWindowModality(Qt::NonModal); // Ensure non-modal and so you can interative with the original window while this one is open
        showTextWindow->setWindowFlags(Qt::Window); // Ensure it behaves as a top-level window which means it can be stacked behind the mainwindow
        showTextWindow->show();

        // Connect the destroyed signal to reset the pointer
        connect(showTextWindow, &QDialog::destroyed, this, [this] {
            showTextWindow = nullptr;
        });
    } else {
        showTextWindow->setText(content);
        showTextWindow->raise(); // Bring the existing window to the front
        showTextWindow->activateWindow();
    }
}


void MainWindow::on_actionView_Labels_triggered()
{
    if ( ui->actionView_Labels->isChecked()==true ) {
        on_cbLabels_stateChanged(true);
    } else {
        on_cbLabels_stateChanged(false);
    }
    showImages(); //changing label state causes image to resize so need to refresh.

}

void MainWindow::on_actionView_Crosshairs_triggered()
{
    if ( ui->actionView_Crosshairs->isChecked()==true ) {
        orthViews->addLines(true);
    } else {
        orthViews->addLines(false);
    }
    showImages(); //changing label state causes image to resize so need to refresh.
}


void MainWindow::on_actionNew_instance_triggered()
{
    QProcess::startDetached(qApp->applicationFilePath(), QStringList());
}


void MainWindow::on_actionAbout_triggered()
{
    QString date = getCompileDate();
    QString version = getVersion();

    // Read the HTML file
    QFile file(":/html/about.html");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning("Unable to open file!");
        return;
    }

    QTextStream in(&file);
    QString content = in.readAll();
    file.close();

    // Replace placeholders with actual values
    content.replace("{{version}}", version);
    content.replace("{{date}}", date);

    // Display the HTML content
    showHelpInfo = new showText(this);
    showHelpInfo->setText(content);
    showHelpInfo->setWindowTitle("About");
    showHelpInfo->setDimensions(500, 250);
    showHelpInfo->show();

    // Connect the destroyed signal to reset the pointer
    connect(showHelpInfo, &QDialog::destroyed, this, [this] {
        showHelpInfo = nullptr;
    });
}

QString MainWindow::getVersion() {
#ifdef APP_VERSION
    return QString(APP_VERSION);
#else
    return QString("Version not available");
#endif
}

QString MainWindow::getCompileDate() {
    return QString(__DATE__) + " " + QString(__TIME__); //these are macros that are only run at compile time.
}

void MainWindow::on_actionSave_nii_triggered()
{

    QString fileName = QFileDialog::getSaveFileName(this,
                                                    tr("Save NIfTI File"), "", tr("NIfTI Files (*.nii *.nii.gz)"));
    if (fileName.isEmpty()) {
        return;
    }

    //create a new nifti object for this function.
    NiftiImage *MWnii = new NiftiImage();

    //use the prospa info to populate the nii object
    convert_prospa_to_nii(dataMW,MWnii);

    //save the nii file to disk
    MWnii->saveImage(fileName);
}


void MainWindow::convert_prospa_to_nii(MWdata *exportdataMW,
                                       NiftiImage *exportnii)
{
    //Dimensions

    int nx = exportdataMW->nrPntsRecon;
    int ny = exportdataMW->nPhase1;
    int nz = exportdataMW->nPhase2;
    int nt = exportdataMW->tDim;

    int dims[8] = {0};
    dims[0] = 4;                    // number of dimensions
    dims[1] = nx;
    dims[2] = ny;
    dims[3] = nz;
    dims[4] = (nt > 0) ? nt : 1;
    dims[5] = 1;
    dims[6] = 1;
    dims[7] = 1;

    exportnii->img = nifti_make_new_nim(dims, DT_FLOAT64, 1);

    //voxel sizes
    exportnii->img->dx = exportdataMW->dRead;
    exportnii->img->dy = exportdataMW->dPhase1;
    exportnii->img->dz = exportdataMW->dPhase2;
    exportnii->img->dt = (nt > 1) ? 1.0 : 0.0;

    //Build affine
    mat44 M;

    memset(&M, 0, sizeof(M));
    M.m[3][3] = 1.0;

    // Helper lambda: map axisDirection -> scaled direction vector
    auto set_axis = [&](int img_axis,
                        double vx, double vy, double vz)
    {
        M.m[0][img_axis] = vx;
        M.m[1][img_axis] = vy;
        M.m[2][img_axis] = vz;
    };

    // X / i axis
    if (exportdataMW->axisDirection[0] == "LR")
        set_axis(0, exportnii->img->dx, 0, 0);
    else if (exportdataMW->axisDirection[0] == "RL")
        set_axis(0, -exportnii->img->dx, 0, 0);
    else if (exportdataMW->axisDirection[0] == "PA")
        set_axis(0, 0, exportnii->img->dx, 0);
    else if (exportdataMW->axisDirection[0] == "AP")
        set_axis(0, 0, -exportnii->img->dx, 0);
    else if (exportdataMW->axisDirection[0] == "SI")
        set_axis(0, 0, 0, -exportnii->img->dx);
    else if (exportdataMW->axisDirection[0] == "IS")
        set_axis(0, 0, 0,  exportnii->img->dx);

    // Y / j axis
    if (exportdataMW->axisDirection[1] == "LR")
        set_axis(1, exportnii->img->dy, 0, 0);
    else if (exportdataMW->axisDirection[1] == "RL")
        set_axis(1, -exportnii->img->dy, 0, 0);
    else if (exportdataMW->axisDirection[1] == "PA")
        set_axis(1, 0, -exportnii->img->dy, 0);
    else if (exportdataMW->axisDirection[1] == "AP")
        set_axis(1, 0,  -exportnii->img->dy, 0);
    else if (exportdataMW->axisDirection[1] == "SI")
        set_axis(1, 0, 0, -exportnii->img->dy);
    else if (exportdataMW->axisDirection[1] == "IS")
        set_axis(1, 0, 0,  exportnii->img->dy);

    // Z / k axis
    if (exportdataMW->axisDirection[2] == "LR")
        set_axis(2, exportnii->img->dz, 0, 0);
    else if (exportdataMW->axisDirection[2] == "RL")
        set_axis(2, -exportnii->img->dz, 0, 0);
    else if (exportdataMW->axisDirection[2] == "PA")
        set_axis(2, 0, exportnii->img->dz, 0);
    else if (exportdataMW->axisDirection[2] == "AP")
        set_axis(2, 0, -exportnii->img->dz, 0);
    else if (exportdataMW->axisDirection[2] == "SI")
        set_axis(2, 0, 0, -exportnii->img->dz);
    else if (exportdataMW->axisDirection[2] == "IS")
        set_axis(2, 0, 0,  exportnii->img->dz);

    //Origin (no slice selection so = 0?)
    M.m[0][3] = 0.0;
    M.m[1][3] = 0.0;
    M.m[2][3] = 0.0;

    // Set qform & sform (portable with nifti1_io)
    exportnii->img->qto_xyz = M;
    exportnii->img->qto_ijk = nifti_mat44_inverse(M);
    exportnii->img->sto_xyz = M;
    exportnii->img->sto_ijk = nifti_mat44_inverse(M);

    float qb, qc, qd, qx, qy, qz, qdx, qdy, qdz, qfac;
    nifti_mat44_to_quatern(M, &qb, &qc, &qd, &qx, &qy, &qz, &qdx, &qdy, &qdz, &qfac);

    exportnii->img->quatern_b = qb;
    exportnii->img->quatern_c = qc;
    exportnii->img->quatern_d = qd;
    exportnii->img->qoffset_x = qx;
    exportnii->img->qoffset_y = qy;
    exportnii->img->qoffset_z = qz;
    exportnii->img->qfac = qfac;

    // Keep pixdim consistent with quaternion decomposition
    exportnii->img->dx = qdx;
    exportnii->img->dy = qdy;
    exportnii->img->dz = qdz;

    exportnii->img->qform_code = NIFTI_XFORM_SCANNER_ANAT;
    exportnii->img->sform_code = NIFTI_XFORM_SCANNER_ANAT;

    //Allocate + copy data
    int64_t nvox = (int64_t)nx * ny * nz * (nt > 0 ? nt : 1);
    double *pdata = (double *)malloc(nvox * sizeof(double));

    if (!pdata) {
        qWarning("Memory allocation failed for NIfTI data.");
        return;
    }

    int idx;
    for (int t = 0; t < nt; ++t)
        for (int k = 0; k < nz; ++k)
            for (int j = 0; j < ny; ++j)
                for (int i = 0; i < nx; ++i)
                {
                    idx = i + j*nx + k*nx*ny + t*nx*ny*nz;

                    if (ui->actionShow_Magnitude->isChecked())
                        pdata[idx] = exportdataMW->magnitudeImage4D[i][j][k][t];
                    else if (ui->actionShow_Phase->isChecked())
                        pdata[idx] = exportdataMW->phaseImage4D[i][j][k][t];
                    else if (ui->actionShow_k_space->isChecked())
                        pdata[idx] = exportdataMW->magnitudeKspace4D[i][j][k][t];
                    else
                        pdata[idx] = 0.0;
                }

    exportnii->img->data = pdata;
}


void MainWindow::on_tloc_valueChanged(int t)
{
    dataMW->set3Dvolume(t);

    if (ui->actionShow_Magnitude->isChecked()==true)
        orthViews->set3DArray(dataMW->magnitudeImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);
    else if (ui->actionShow_Phase->isChecked()==true)
        orthViews->set3DArray(dataMW->phaseImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);
    else if (ui->actionShow_k_space->isChecked()==true)
        orthViews->set3DArray(dataMW->magnitudeKspace,dataMW->nrPnts,dataMW->nPhase1,dataMW->nPhase2);

    showImages();
}


void MainWindow::on_actionShow_k_space_triggered()
{

    // Show kspace data
    //data needs to be loaded and it needs to be Prospa data
    if (dataLoaded==false || dataMW==nullptr) {
        QMessageBox::information(nullptr,"No kspace data available!","Open a Prospa file first!");
        ui->actionShow_k_space->setChecked(false);
        return;
    }

    //stop the k-space option from being deselected (only selecting another will do this)
    ui->actionShow_k_space->setEnabled(false);
    //deselect and enable other view options
    ui->actionShow_Magnitude->setEnabled(true);
    ui->actionShow_Magnitude->setChecked(false);
    ui->actionShow_Phase->setEnabled(true);
    ui->actionShow_Phase->setChecked(false);

    //hide wrapping and smoothing on kspace data
    ui->wrapGroupBox->setVisible(false);
    ui->smoothingGroupBox->setVisible(false);

    if (dataMW->overSampling=="yes") {
        //oversampling is always shown for kspace so check the menu option and disable it
        ui->actionShow_oversampling->setChecked(true);
        ui->actionShow_oversampling->setEnabled(false);
    }

    ui->actionView_Labels->setVisible(false); //hide the labels menu entry

    //enable the widgets
    activateWidgets(true);

    //prepare the OrthogonalViews object
    orthViews->setPixelDims(dataMW->dRead, dataMW->dPhase1, dataMW->dPhase2);
    orthViews->set3DArray(dataMW->magnitudeKspace,dataMW->nrPnts,dataMW->nPhase1,dataMW->nPhase2);
    orthViews->setDisplayLimits(kspaceDisplayMin,kspaceDisplayMax);
    //orthViews->addLines(true);

    //intialize widgets with settings
    initializeWidgets(dataMW->nrPnts, dataMW->nPhase1, dataMW->nPhase2);

    on_cbLabels_stateChanged(false); //hide the labels themselves

    //update the min/max values
    ui->minEdit->setText(QString::number(kspaceDisplayMin,'f',3));
    ui->maxEdit->setText(QString::number(kspaceDisplayMax,'f',3));

    showImages();


}


void MainWindow::on_readProfile_clicked()
{
    //create and show the profile in a new window if window doesn't exist already
    if (readProfileUI==nullptr) {
        readProfileUI = new spectrumView(this);
        readProfileUI->show();

        // Connect the custom windowClosed signal to reset the pointer
        connect(readProfileUI, &spectrumView::windowClosed, this, [this] {
            readProfileUI = nullptr;
            ui->readProfile->setChecked(false);
        });
    }

    handleProfiles(readProfileUI,ui->readProfile,0);

}

void MainWindow::on_phase1Profile_clicked()
{
    //create and show the profile in a new window if window doesn't exist already
    if (phase1ProfileUI==nullptr) {
        phase1ProfileUI = new spectrumView(this);
        phase1ProfileUI->show();

        // Connect the custom windowClosed signal to reset the pointer
        connect(phase1ProfileUI, &spectrumView::windowClosed, this, [this] {
            phase1ProfileUI = nullptr;
            ui->phase1Profile->setChecked(false);
        });
    }

    handleProfiles(phase1ProfileUI,ui->phase1Profile,1);
}

void MainWindow::on_phase2Profile_clicked()
{
    //create and show the profile in a new window if window doesn't exist already
    if (phase2ProfileUI==nullptr) {
        phase2ProfileUI = new spectrumView(this);
        phase2ProfileUI->show();

        // Connect the custom windowClosed signal to reset the pointer
        connect(phase2ProfileUI, &spectrumView::windowClosed, this, [this] {
            phase2ProfileUI = nullptr;
            ui->phase2Profile->setChecked(false);
        });
    }

    handleProfiles(phase2ProfileUI,ui->phase2Profile,2);
}


void MainWindow::on_volumeProfile_clicked()
{
    if (dataMW->tDim<2) { // don't continue if not multivolume
        ui->volumeProfile->setChecked(false);
        return;
    }
    //create and show the profile in a new window if window doesn't exist already
    if (volumeProfileUI==nullptr) {
        volumeProfileUI = new spectrumView(this);
        volumeProfileUI->show();

        // Connect the custom windowClosed signal to reset the pointer
        connect(volumeProfileUI, &spectrumView::windowClosed, this, [this] {
            volumeProfileUI = nullptr;
            ui->volumeProfile->setChecked(false);
        });
    }

    handleProfiles(volumeProfileUI,ui->volumeProfile,3);
}

void MainWindow::handleProfiles(spectrumView *ProfileUI, QPushButton *button, int dim) {
    if (dataLoaded==false || orthViews == nullptr) {
        QMessageBox::critical(nullptr,"No data loaded!","You must open a dataset to use this feature!");
        button->setChecked(false);
        return; //don't do anything if no data loaded
    }

    if (button->isChecked() == false) {
        if (ProfileUI != nullptr) {
            ProfileUI->close();  // This triggers the closeEvent and destroys the window
            ProfileUI = nullptr;
            return;
        }
    }

    //apply the offsets
    int read=ui->xloc->value();
    int phase1=ui->yloc->value();
    int phase2=ui->zloc->value();


    QVector<double> xvals,yvals;
    QString title;
    QString xlabel;
    QColor lineColour;
    qreal xAxisMin,xAxisMax;

    // ------------------ for magnitude image and phase image profiles ---------------------
    if (ui->actionShow_k_space->isChecked()==false) {
        RealVector3D imgData;
        RealVector4D imgData4D;
        if (ui->actionShow_Magnitude->isChecked()==true) {
            // Use the magnitude image data
            imgData = dataMW->magnitudeImage;
            imgData4D = dataMW->magnitudeImage4D;
        } else if (ui->actionShow_Phase->isChecked() == true) {
            // Use the phase image data
            imgData = dataMW->phaseImage;
            imgData4D = dataMW->phaseImage4D;
        }


        if (dim==0) { //read profile
            double FOV;
            if (ui->actionShow_oversampling->isChecked() == true) {
                FOV = dataMW->fovRead*dataMW->overSamplingFactor;
            } else {
                FOV = dataMW->fovRead;
            }

            double xinc=dataMW->dRead;
            double xmin=-0.5*(FOV-xinc); //-xinc because we actually want the jumps
            int n=dataMW->nrPntsRecon;
            //read the relevant data into QVectors
            for (int k=0; k<n; k++) {
                xvals.append(xmin+k*xinc);
                yvals.append(imgData[k][phase1][phase2]);
            }
            title="Profile along " + dataMW->axisDirection[0] + \
                            "(" + dataMW->axisDirection[1] + " loc: " + QString::number(phase1) + \
                            "; " + dataMW->axisDirection[2] + " loc: " + QString::number(phase2) + ")";
            xlabel=dataMW->axisDirection[0]+" (mm)";
            lineColour=Qt::darkRed;
            xAxisMin=-FOV/2; xAxisMax=FOV/2; //set xaxes limits
        }
        else if (dim==1) { //phase1 profile
            double FOV=dataMW->fovPhase1;
            double xinc=dataMW->dPhase1;
            double xmin=-0.5*(FOV-xinc); //-xinc because we actually want the jumps
            int n=dataMW->nPhase1;
            //read the relevant data into QVectors
            for (int k=0; k<n; k++) {
                xvals.append(xmin+k*xinc);
                yvals.append(imgData[read][k][phase2]);
            }
            title="Profile along " + dataMW->axisDirection[1] + \
                    "(" + dataMW->axisDirection[0] + " loc: " + QString::number(read) + \
                    "; " + dataMW->axisDirection[2] + " loc: " + QString::number(phase2) + ")";
            xlabel=dataMW->axisDirection[1]+" (mm)";
            lineColour=Qt::darkGreen;
            xAxisMin=-FOV/2; xAxisMax=FOV/2; //set xaxes limits
        }
        else if (dim==2) { //phase2 profile
            double FOV=dataMW->fovPhase2;
            double xinc=dataMW->dPhase2;
            double xmin=-0.5*(FOV-xinc); //-xinc because we actually want the jumps
            int n=dataMW->nPhase2;
            //read the relevant data into QVectors
            for (int k=0; k<n; k++) {
                xvals.append(xmin+k*xinc);
                yvals.append(imgData[read][phase1][k]);
            }
            title="Profile along " + dataMW->axisDirection[2] + \
                    "(" + dataMW->axisDirection[0] + " loc: " + QString::number(read) + \
                    "; " + dataMW->axisDirection[1] + " loc: " + QString::number(phase1) + ")";
            xlabel=dataMW->axisDirection[2]+" (mm)";
            lineColour=Qt::darkBlue;
            xAxisMin=-FOV/2; xAxisMax=FOV/2; //set xaxes limits
        }
        else if (dim==3) {
            double xmin=0;
            double xinc=1;
            int n=dataMW->tDim;

            //read the relevant data into QVectors
            for (int k=0; k<n; k++) {
                xvals.append(xmin+k*xinc);
                yvals.append(imgData4D[read][phase1][phase2][k]);
            }
            title="Time Series " + dataMW->axisDirection[2] + \
                    "(" + dataMW->axisDirection[0] + " loc: " + QString::number(read) + \
                    "; " + dataMW->axisDirection[1] + " loc: " + QString::number(phase1) + \
                    "; " + dataMW->axisDirection[2] + " loc: " + QString::number(phase2) + ")";
            xlabel="Volume number";
            lineColour=Qt::black;
            //since volume number is integer set axis accordingly
            ProfileUI->xAxis->setLabelFormat("%d");
            xAxisMin=0; xAxisMax=n-1; //set xaxes limits
        }
    }

    // ------------------ for k-space profiles ---------------------
    if (ui->actionShow_k_space->isChecked()==true) {
        if (dim==0) { //read profile
            double xmin=0;
            double xinc=dataMW->dwellTime;
            int n=dataMW->nrPnts;
            //read the relevant data into QVectors
            for (int k=0; k<n; k++) {
                xvals.append(xmin+k*xinc);
                yvals.append(dataMW->magnitudeKspace[k][phase1][phase2]);
            }
            title="Profile along Read direction (loc phase1: " + QString::number(phase1) + ", phase2: " + QString::number(phase2) + ")";
            xlabel="Time (us)";
            lineColour=Qt::darkRed;
            xAxisMin=0; xAxisMax=(n-1)*xinc; //set xaxes limits
        }
        else if (dim==1) { //phase1 profile
            double xmin=0;
            double xinc=1;
            int n=dataMW->nPhase1;
            //read the relevant data into QVectors
            for (int k=0; k<n; k++) {
                xvals.append(xmin+k*xinc);
                yvals.append(dataMW->magnitudeKspace[read][k][phase2]);
            }
            title="Profile along Phase1 direction (loc read: " + QString::number(read) + ", phase2: " + QString::number(phase2) + ")";
            lineColour=Qt::darkGreen;
            //since k space use integer set axis accordingly
            ProfileUI->xAxis->setLabelFormat("%d");
            xAxisMin=0; xAxisMax=n-1; //set xaxes limits
        }
        else if (dim==2) { //phase2 profile
            double xmin=-0.5*(dataMW->fovPhase2);
            double xinc=dataMW->dPhase2;
            int n=dataMW->nPhase2;
            //read the relevant data into QVectors
            for (int k=0; k<n; k++) {
                xvals.append(xmin+k*xinc);
                yvals.append(dataMW->magnitudeKspace[read][phase1][k]);
            }
            title="Profile along Phase2 direction (loc read: " + QString::number(read) + ", phase1: " + QString::number(phase1) + ")";
            lineColour=Qt::darkBlue;
            //since k space use integer set axis accordingly
            ProfileUI->xAxis->setLabelFormat("%d");
            xAxisMin=0; xAxisMax=n-1; //set xaxes limits
        }
        else if (dim==3) {
            double xmin=0;
            double xinc=1;
            int n=dataMW->tDim;

            //read the relevant data into QVectors
            for (int k=0; k<n; k++) {
                xvals.append(xmin+k*xinc);
                yvals.append(dataMW->magnitudeImage4D[read][phase1][phase2][k]);
            }
            title="Time Series (location Read:" + QString::number(read) + \
                    "; Phase1: " + QString::number(phase1) + \
                    "; Phase2: "  + QString::number(phase2) + ")";
            lineColour=Qt::black;
            //since volume number use integer set axis accordingly
            ProfileUI->xAxis->setLabelFormat("%d");
            xAxisMin=0; xAxisMax=n-1; //set xaxes limits
        }
    }

    ProfileUI->showXYdata(xvals,yvals);
    ProfileUI->setTitle(title);
    ProfileUI->setLineColour(lineColour);
    ProfileUI->xAxis->setTitleText(xlabel);
    ProfileUI->xAxis->setRange(xAxisMin, xAxisMax);
}

void MainWindow::on_wrapReset_clicked()
{
    ui->phase1Slider->setValue(0);
    ui->phase2Slider->setValue(0);
}

void MainWindow::smoothingUpdate()
{
    //get the smoothing factor into a positive valued double
    double sigma=fabs(ui->smoothFactorEdit->text().toDouble());
    //now echo this back
    ui->smoothFactorEdit->setText(QString::number(sigma));
    QString toolTip="Sigma(mm)   : "+QString::number(sigma)+"\n"+
                    "FWHH(mm)    : "+QString::number(sigma*2.4)+"\n"+
                    "FWHH(voxels): "+QString::number(sigma*2.4/dataMW->dRead)+"x"+
                    QString::number(sigma*2.4/dataMW->dPhase1)+"x"+
                    QString::number(sigma*2.4/dataMW->dPhase2);
    ui->smoothFactorEdit->setToolTip(toolTip);

    //may take a while so set the wait cursor
    QApplication::setOverrideCursor(Qt::WaitCursor);

    //start by regenerating the unsmoothed data
    dataMW->regenerateImageSpace(TRIM);

    if (ui->cbSmoothing->isChecked()==true) {
        //get smoothing factor
        double sigma=ui->smoothFactorEdit->text().toDouble();
        int type=ui->cbSmoothType->currentIndex();

        //smooth entire 4D magnitude image space if sigma non-zero
        if (sigma!=0) {
            double pixDim[3];
            pixDim[0]= dataMW->dRead; pixDim[1]=dataMW->dPhase1; pixDim[2]=dataMW->dPhase2;
            ApplySmoothing4D(pixDim,dataMW->magnitudeImage4D,sigma,type);
        }
    }

    //retrieve the 3D volume in the viewer
    dataMW->set3Dvolume(ui->tloc->value());

    //load in the 3D array to orthView and display
    orthViews->set3DArray(dataMW->magnitudeImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);
    showImages();

    //set the cursor back to normal
    QApplication::restoreOverrideCursor();
}

void MainWindow::on_smoothFactorEdit_returnPressed()
{
    if (ui->cbSmoothing->isChecked()==true)
        smoothingUpdate();
}

void MainWindow::on_cbSmoothType_currentIndexChanged(int index)
{
    Q_UNUSED(index);

    if (ui->cbSmoothing->isChecked()==true)
        smoothingUpdate();
}


void MainWindow::on_actionShow_oversampling_triggered()
{
    //may take a while so set the wait cursor
    QApplication::setOverrideCursor(Qt::WaitCursor);

    TRIM=!ui->actionShow_oversampling->isChecked();

    dataMW->regenerateImageSpace(TRIM);
    orthViews->set3DArray(dataMW->magnitudeImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);

    //remember state of 1D exports
    bool showReadProfile = ui->readProfile->isChecked();
    bool showPhase1Profile = ui->phase1Profile->isChecked();
    bool showPhase2Profile = ui->phase2Profile->isChecked();
    bool showVolumeProfile = ui->volumeProfile->isChecked();

    initializeWidgets(dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);
    if (ui->cbSmoothing->isChecked()==true)
        smoothingUpdate();

    //restore 1D export status that was cleared by initializeWidgets
    ui->readProfile->setChecked(showReadProfile);
    ui->phase1Profile->setChecked(showPhase1Profile);
    ui->phase2Profile->setChecked(showPhase2Profile);
    ui->volumeProfile->setChecked(showVolumeProfile);

    //set the cursor back to normal
    QApplication::restoreOverrideCursor();
}


void MainWindow::on_actionCISCView_Manual_triggered()
{
    QString date = getCompileDate();
    QString version = getVersion();

    // Read the HTML file
    QFile file(":/html/manual.html");
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        qWarning("Unable to open file!");
        return;
    }

    QTextStream in(&file);
    QString content = in.readAll();
    file.close();

    // Replace placeholders with actual values
    content.replace("{{version}}", version);
    content.replace("{{date}}", date);

    // Display the HTML content
    showManualInfo = new showText(this);
    showManualInfo->setWindowTitle("CISCView Manual");
    showManualInfo->setText(content);
    showManualInfo->setDimensions(750, 480);
    showManualInfo->show();

    // Connect the destroyed signal to reset the pointer
    connect(showManualInfo, &QDialog::destroyed, this, [this] {
        showManualInfo = nullptr;
    });
}

void MainWindow::on_phase1Slider_valueChanged(int value)
{
    //apply phase wrapping to magnitudeImage4D in  phase1 dimension
    ui->lphase1wrap->setText("Phase 1 ("+QString::number(value)+")"); //update the Label to show wrapping
    dataMW->wrapDimension4D(1,value); //the true bit applies wrap to original (unwrapped) magnitude data

    if (ui->actionShow_Magnitude->isChecked()==true)
        orthViews->set3DArray(dataMW->magnitudeImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);
    if (ui->actionShow_Phase->isChecked()==true)
        orthViews->set3DArray(dataMW->phaseImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);

    showImages();
}

void MainWindow::on_phase2Slider_valueChanged(int value)
{
    //apply phase wrapping to magnitudeImage4D in  phase2 dimension
    ui->lphase2wrap->setText("Phase 2 ("+QString::number(value)+")"); //update the Label to show wrapping
    dataMW->wrapDimension4D(2,value); //the true bit applies wrap to original (unwrapped) magnitude data

    if (ui->actionShow_Magnitude->isChecked()==true)
        orthViews->set3DArray(dataMW->magnitudeImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);
    if (ui->actionShow_Phase->isChecked()==true)
        orthViews->set3DArray(dataMW->phaseImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);
    showImages();
}


void MainWindow::on_actionShow_Magnitude_triggered()
{
    // Show magnitude image space images

    //data needs to be loaded
    if (dataLoaded==false ) {
        QMessageBox::information(nullptr,"No data available!","Open an image file first!");
        ui->actionShow_Magnitude->setChecked(false);
        return;
    }


    //stop the k-space option from being deselected (only selecting another will do this)
    ui->actionShow_Magnitude->setEnabled(false);
    //deselect and enable other view options
    ui->actionShow_k_space->setEnabled(true);
    ui->actionShow_k_space->setChecked(false);
    ui->actionShow_Phase->setEnabled(true);
    ui->actionShow_Phase->setChecked(false);

    //enable the labels checkbox
    ui->actionView_Labels->setVisible(true); //make  the labels menu item visible

    //show wrapping and smoothing on image data
    ui->wrapGroupBox->setVisible(true);
    ui->smoothingGroupBox->setVisible(true);

    //now enable the show oversampling and set it to the correct setting
    if (dataMW->overSampling=="yes") {
        ui->actionShow_oversampling->setEnabled(true);
        ui->actionShow_oversampling->setChecked(!TRIM);
    }

    //prepare the OrthogonalViews object
    orthViews->setPixelDims(dataMW->dRead, dataMW->dPhase1, dataMW->dPhase2);
    orthViews->set3DArray(dataMW->magnitudeImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);
    orthViews->setDisplayLimits(imageDisplayMin,imageDisplayMax);

    //intialize widgets with settings
    initializeWidgets(dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);

    //enable the widgets
    activateWidgets(true);

    //show labels (if box checked) and showImages();
    if ( ui->actionView_Labels->isChecked()==true ) {
        on_cbLabels_stateChanged(true);
    } else {
        on_cbLabels_stateChanged(false);
    }


    //update the min/max values
    ui->minEdit->setText(QString::number(imageDisplayMin));
    ui->maxEdit->setText(QString::number(imageDisplayMax));

    showImages(); //changing label state causes image to resize so need to refresh.
}


void MainWindow::on_actionShow_Phase_triggered()
{
    // Show phase images

    //data needs to be loaded and it needs to be Prospa data
    if (dataLoaded==false || dataMW==nullptr) {
        QMessageBox::information(nullptr,"No kspace data available!","Open a Prospa file first!");
        ui->actionShow_Phase->setChecked(false);
        return;
    }

    //stop the k-space option from being deselected (only selecting another will do this)
    ui->actionShow_Phase->setEnabled(false);
    //deselect and enable other view options
    ui->actionShow_k_space->setEnabled(true);
    ui->actionShow_k_space->setChecked(false);
    ui->actionShow_Magnitude->setEnabled(true);
    ui->actionShow_Magnitude->setChecked(false);

    //enable the labels checkbox
    ui->actionView_Labels->setVisible(true); //make  the labels menu item visible

    //show wrapping and smoothing on image data
    ui->wrapGroupBox->setVisible(true);
    ui->smoothingGroupBox->setVisible(true);

    //now enable the show oversampling and set it to the correct setting
    if (dataMW->overSampling=="yes") {
        ui->actionShow_oversampling->setEnabled(true);
        ui->actionShow_oversampling->setChecked(!TRIM);
    }

    //prepare the OrthogonalViews object
    orthViews->setPixelDims(dataMW->dRead, dataMW->dPhase1, dataMW->dPhase2);
    orthViews->set3DArray(dataMW->phaseImage,dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);
    orthViews->setDisplayLimits(phaseDisplayMin,phaseDisplayMax);

    //intialize widgets with settings
    initializeWidgets(dataMW->nrPntsRecon,dataMW->nPhase1,dataMW->nPhase2);

    //enable the widgets
    activateWidgets(true);

    //show labels (if box checked) and showImages();
    if ( ui->actionView_Labels->isChecked()==true ) {
        on_cbLabels_stateChanged(true);
    } else {
        on_cbLabels_stateChanged(false);
    }

    //update the min/max values
    ui->minEdit->setText(QString::number(phaseDisplayMin));
    ui->maxEdit->setText(QString::number(phaseDisplayMax));

    showImages(); //changing label state causes image to resize so need to refresh.
}


void MainWindow::on_refreshButton_clicked()
{
    //this is only called when the Refresh button is pressed or when return pressed in min/max boxes

    //get the current min/max values from UI
    double min = ui->minEdit->text().toDouble();
    double max = ui->maxEdit->text().toDouble();

   //update the min max values for the current selected image type
    if (ui->actionShow_Magnitude->isChecked()==true) {
        imageDisplayMin=min;
        imageDisplayMax=max;
    }
    if (ui->actionShow_Phase->isChecked()==true) {
        phaseDisplayMin=min;
        phaseDisplayMax=max;
    }
    if (ui->actionShow_k_space->isChecked()==true) {
        kspaceDisplayMin=min;
        kspaceDisplayMax=max;
    }
    showImages();
}

void MainWindow::onPluginLogMessage(const QString& message) {
    pluginOutputLog += message;
    if (pluginOutputWindow) {
        pluginOutputWindow->setText(pluginOutputLog);
    }
}

void MainWindow::on_actionRunPlugin_triggered()
{
    //data needs to be loaded first
    if (dataLoaded==false || dataMW==nullptr) {
        QMessageBox::information(nullptr,"data available!","Open a Prospa file first!");
        return;
    }

    // The user must provide the path to the Python interpreter and the script

    QString pythonPath = m_pythonDir;  // or use a config dialog to let user choose
    QString pluginPath = m_pluginDir;

    qDebug() << "Python Path: " << pythonPath;

    if (pluginPath=="not set") {
        QMessageBox::critical(nullptr, "Error", "Plugin directory not set! Please set the plugin directory in settings.");
        return;
    }

    QString scriptPath = QFileDialog::getOpenFileName(
        this,
        tr("Select python plugin"),
        pluginPath,  // Set the initial directory to the current working directory
        tr("Python plugin (*.py);;All Files (*)")
        );

    //check if cancel is pressed
    if (scriptPath.isEmpty()) {
        return;
    }

    //OK we are runnign the plugin...
    
    // Clear previous log
    pluginOutputLog.clear();

    PluginManager pluginManager;
    //connect the plugin log signal to our slot to capture output
    connect(&pluginManager, &PluginManager::logMessageAdded,
            this, &MainWindow::onPluginLogMessage);

    if (pluginManager.runPlugin(pythonPath, scriptPath, *dataMW)) {
        // Refresh time control from plugin-updated data and clamp current index.
        const int newTDim = qMax(1, dataMW->tDim);
        ui->tloc->setRange(0, newTDim - 1);
    
        const int clampedT = qBound(0, ui->tloc->value(), newTDim - 1);
        ui->tloc->setValue(clampedT);
    
        // Refresh the 3D volume display.
        dataMW->set3Dvolume(clampedT);
        on_actionShow_Magnitude_triggered();
    } else {
        QMessageBox::critical(nullptr, "Error", "Failed to execute plugin script. See output window for details.");
    }
}


void MainWindow::on_actionShow_plugin_output_triggered()
{
    if (!pluginOutputWindow) { // Check if the plugin output window is already open)
        pluginOutputWindow = new showText(this);

        pluginOutputWindow->setAttribute(Qt::WA_DeleteOnClose); // Ensure the window is deleted when closed (no need for signals or slots!
        pluginOutputWindow->setWindowTitle("Plugin Output");
        pluginOutputWindow->setWindowModality(Qt::NonModal); // Ensure non-modal and so you can interative with the original window while this one is open
        pluginOutputWindow->setDimensions(600, 400);
        pluginOutputWindow->show();

        if (pluginOutputLog.isEmpty()) {
            pluginOutputWindow->setText("Plugin Output will appear here...");
        } else {
            pluginOutputWindow->setText(pluginOutputLog);
        }


        // Clear the member when the dialog is destroyed (no delete here)
        connect(pluginOutputWindow, &QObject::destroyed, this, [this] {
            pluginOutputWindow = nullptr;
        });
    } else { // If the window is already open, bring it to the front
        pluginOutputWindow->raise(); // Bring the window to the top
        pluginOutputWindow->activateWindow(); // Focus on the window
    }
}

void MainWindow::updateDisplaySliders(double min, double max) {
    double pixelRange, pixelMin, pixelMax;
    double newWindow, newCentre;
    double grad,midpoint,diffFromMidpoint,sliderCentreValue;

    if (ui->actionShow_Magnitude->isChecked()==true) {
        imageDisplayMin=min;
        imageDisplayMax=max;
        //these are defaults based on the image data
        pixelMin = dataMW->imageMinValue;
        pixelMax = dataMW->imageMaxValue;
        //now check if the max is above the current max and if so update the slider range to accomodate this
        if (min < pixelMin) pixelMin = min;
        if (max > pixelMax) pixelMax = max;

        pixelRange = pixelMax - pixelMin;
    }
    if (ui->actionShow_Phase->isChecked()==true) {
        phaseDisplayMin=min;
        phaseDisplayMax=max;
        //These are the defaults
        pixelMin = -3.1415;
        pixelMax = 3.1415;
        //now check if the max is above the current max and if so update the slider range to accomodate this
        if (min < pixelMin) pixelMin = min;
        if (max > pixelMax) pixelMax = max;

        pixelRange = pixelMax - pixelMin;
    }
    if (ui->actionShow_k_space->isChecked()==true) {
        kspaceDisplayMin = min;
        kspaceDisplayMax = max;
        //These are the defaults based on the image dat
        pixelMin = 0;
        pixelMax = log(dataMW->imageMaxValue);
        //now check if the max is above the current max and if so update the slider range to accomodate this
        if (min < pixelMin) pixelMin = min;
        if (max > pixelMax) pixelMax = max;

        pixelRange = pixelMax - pixelMin;
    }

    //Calculate slider position
    newWindow=(max-min)/pixelRange; //multiply by SLIDERLIMIT to convert to int for slider
    newCentre=(min+max)/2.0;
    midpoint = (pixelMax + pixelMin)/2.0;
    grad=pixelRange/(2*SLIDERLIMIT); //steps on the slider
    diffFromMidpoint = newCentre - midpoint;
    sliderCentreValue = diffFromMidpoint / grad;
    ui->sl_displayWindow->setSliderPosition(qRound(SLIDERLIMIT*newWindow/2));
    ui->sl_displayCentre->setSliderPosition(qRound(sliderCentreValue));
}

void MainWindow::on_sl_displayCentre_valueChanged(int value)
{
    if (ui->sl_displayCentre->isSliderDown()==false) return; //if not down then slider is moved by programming so don't update min/max
    updateDisplayMinMax();
    showImages();
}


void MainWindow::on_sl_displayWindow_valueChanged(int value)
{
    if (ui->sl_displayWindow->isSliderDown()==false) return; //if not down then slider is moved by programming so don't update min/max
    updateDisplayMinMax();
    showImages();
}


void MainWindow::on_minEdit_returnPressed()
{
    updateDisplaySliders(ui->minEdit->text().toDouble(), ui->maxEdit->text().toDouble());
    showImages();
}


void MainWindow::on_maxEdit_returnPressed()
{
    updateDisplaySliders(ui->minEdit->text().toDouble(), ui->maxEdit->text().toDouble());
    showImages();
}




