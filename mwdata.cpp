#include "mwdata.h"

//these function defs are in fft3d.cpp
ComplexVector3D fft3D(const ComplexVector3D& inputData);
ComplexVector3D fftshift3D(const ComplexVector3D& x);
RealVector3D fftshift3D(const RealVector3D& x);

MWdata::MWdata() {
    axisDirection = QVector<QString>(3);//this QVector holds the direction of read, phase1 and phase2 axes.
}

MWdata::~MWdata() {}

void MWdata::set3Dvolume(int t)
{
    if (t >= tDim || t < 0) throw std::out_of_range("Index out of range when requesting 3D volume from 4D stack");
    else {
        if (!magnitudeImage4D.isEmpty()
            && !magnitudeImage4D[0].isEmpty()
            && !magnitudeImage4D[0][0].isEmpty()
            && !magnitudeImage4D[0][0][0].isEmpty()) {
            const int dim1 = qMin(nrPntsRecon, magnitudeImage4D.size());
            const int dim2 = qMin(nPhase1, magnitudeImage4D[0].size());
            const int dim3 = qMin(nPhase2, magnitudeImage4D[0][0].size());
            const int tIdx = qMin(t, magnitudeImage4D[0][0][0].size() - 1);
            magnitudeImage = extractVolume(magnitudeImage4D, dim1, dim2, dim3, tIdx);
        }
        if (!phaseImage4D.isEmpty()
            && !phaseImage4D[0].isEmpty()
            && !phaseImage4D[0][0].isEmpty()
            && !phaseImage4D[0][0][0].isEmpty()) {
            const int dim1 = qMin(nrPntsRecon, phaseImage4D.size());
            const int dim2 = qMin(nPhase1, phaseImage4D[0].size());
            const int dim3 = qMin(nPhase2, phaseImage4D[0][0].size());
            const int tIdx = qMin(t, phaseImage4D[0][0][0].size() - 1);
            phaseImage = extractVolume(phaseImage4D, dim1, dim2, dim3, tIdx);
        }
        if (!magnitudeKspace4D.isEmpty()
            && !magnitudeKspace4D[0].isEmpty()
            && !magnitudeKspace4D[0][0].isEmpty()
            && !magnitudeKspace4D[0][0][0].isEmpty()) {
            const int dim1 = qMin(nrPnts, magnitudeKspace4D.size());
            const int dim2 = qMin(nPhase1, magnitudeKspace4D[0].size());
            const int dim3 = qMin(nPhase2, magnitudeKspace4D[0][0].size());
            const int tIdx = qMin(t, magnitudeKspace4D[0][0][0].size() - 1);
            magnitudeKspace = extractVolume(magnitudeKspace4D, dim1, dim2, dim3, tIdx);
        }
        tvol=t; //set the public member variable for current volume in magnitudeImage
    }
}

void MWdata::loadData4D(QString parameterFile, QString dataFile, QString trajectoryFile, FlipSettings flipSettings) {
    //make these variables available to the object
    this->parameterFile = parameterFile;
    this->dataFile = dataFile;
    this->trajectoryFile = trajectoryFile;
    this->flipSettings = flipSettings;

    //first load in the parameters. These are needed before 3D data loaded in
    if (loadParameters() == false) return;

    //get data into a 4D complex vector (stored in the public reordered buffer)
    kspaceReordered4D = readComplexData4D();

    //prepare the sizes of the 4D data.
    //      Magnitude are [read][phase1][phase2][time]
    //      complex are [phase2][phase1][read][time]

    //Magnitude kspace first
    magnitudeKspace4D.resize(nrPnts);
    for (int x = 0; x < nrPnts; ++x) {
        magnitudeKspace4D[x].resize(nPhase1);
        for (int y = 0; y < nPhase1; ++y) {
            magnitudeKspace4D[x][y].resize(nPhase2);
            for (int z = 0; z < nPhase2; ++z) {
                magnitudeKspace4D[x][y][z].resize(tDim);
            }
        }
    }

    //magnitude image (takes into account oversampling)
    magnitudeImage4D.resize(nrPnts);
    for (int x = 0; x < nrPnts; ++x) {
        magnitudeImage4D[x].resize(nPhase1);
        for (int y = 0; y < nPhase1; ++y) {
            magnitudeImage4D[x][y].resize(nPhase2);
            for (int z = 0; z < nPhase2; ++z) {
                magnitudeImage4D[x][y][z].resize(tDim);
            }
        }
    }

    //phase image (takes into account oversampling)
    phaseImage4D.resize(nrPnts);
    for (int x = 0; x < nrPnts; ++x) {
        phaseImage4D[x].resize(nPhase1);
        for (int y = 0; y < nPhase1; ++y) {
            phaseImage4D[x][y].resize(nPhase2);
            for (int z = 0; z < nPhase2; ++z) {
                phaseImage4D[x][y][z].resize(tDim);
            }
        }
    }

    //Complex next
    imageData4D.resize(nPhase2);
    for (int z = 0; z < nPhase2; ++z) {
        imageData4D[z].resize(nPhase1);
        for (int y = 0; y < nPhase1; ++y) {
            imageData4D[z][y].resize(nrPnts);
            for (int x = 0; x < nrPnts; ++x) {
                imageData4D[z][y][x].resize(tDim);
            }
        }
    }

    //now we have kspace data and empty imagespace arrays let's generate the imagespace data
    regenerateImageSpace(true);

    //read volume 0 into the magnitudeImage and magnitudeKspace
    set3Dvolume(0);
}

void MWdata::regenerateImageSpace(bool trimOversampling) {
    //this is a separate function to allow quicker regeneration of original image data (e.g. for smoothing)

    //Work on each timepoint separately
    for (int t=0; t<tDim; ++t) {

        //extract the 3D kspace data from the reordered k-space buffer
        kspaceData=extractVolume(kspaceReordered4D,nrPnts,nPhase1,nPhase2,t);

        //calculate magnitude kspace for visualizing
        magnitudeKspace=calculateMagnitude(kspaceData);
        compileVolume4D(magnitudeKspace4D,nrPnts,nPhase1,nPhase2,t,magnitudeKspace);

        //shift half in each dim  and do 3D FT of the complex kspace data
        imageData = fft3D(fftshift3D(kspaceData));
        compileVolume4D(imageData4D,nrPnts,nPhase1,nPhase2,t,imageData);

        //get the magnitude data and shift half
        magnitudeImage = fftshift3D(calculateMagnitude(imageData));

        //gett the phase Image and shift half
        phaseImage = fftshift3D(calculatePhase(imageData));

        //Compile the magnitude and phase images into the 4D data
        //trim the images if oversampling
        if (overSampling=="yes" && trimOversampling==true) {
            nrPntsRecon=nrPnts/2;
            // Trim the elements at either end of the first dimension
            magnitudeImage.erase(magnitudeImage.begin(), magnitudeImage.begin() + nrPntsRecon / 2);
            magnitudeImage.erase(magnitudeImage.end() - nrPntsRecon / 2, magnitudeImage.end());
            compileVolume4D(magnitudeImage4D,nrPntsRecon,nPhase1,nPhase2,t,magnitudeImage);
            //do the same for the phase Image
            phaseImage.erase(phaseImage.begin(), phaseImage.begin() + nrPntsRecon / 2);
            phaseImage.erase(phaseImage.end() - nrPntsRecon / 2, phaseImage.end());
            compileVolume4D(phaseImage4D,nrPntsRecon,nPhase1,nPhase2,t,phaseImage);
        } else {
            nrPntsRecon=nrPnts;
            compileVolume4D(magnitudeImage4D,nrPnts,nPhase1,nPhase2,t,magnitudeImage);
            compileVolume4D(phaseImage4D,nrPnts,nPhase1,nPhase2,t,phaseImage);
        }
    }

    //now we need to phase wrap the 4D data
    int shift0=dim0shift; int shift1=dim1shift; int shift2=dim2shift; //how much to we need to phase wrap?
    dim0shift=dim1shift=dim2shift=0; //since regeneration, all dimXshifts are zero
    wrapDimension4D(0,shift0);
    wrapDimension4D(1,shift1);
    wrapDimension4D(2,shift2);

    //now we have our magnitude image we can work out the min/max values
    calculateMinMax4D(magnitudeImage4D);

}



//Read in key = values pairs
bool MWdata::loadParameters() {
    QFile file(parameterFile);
    if (!file.open(QIODevice::ReadOnly | QIODevice::Text)) {
        QMessageBox::critical(nullptr, "File Open Error", "Unable to open file: " + parameterFile);
        return false;
    }

    QTextStream in(&file);
    while (!in.atEnd()) {
        QString line = in.readLine();
        QStringList fields = line.split(" = ");
        if (fields.size() != 2)
            continue;

        QString key = fields[0].trimmed();
        QString value = fields[1].trimmed();

        // Remove the quotes if the value is enclosed in double quotes
        if (value.startsWith("\"") && value.endsWith("\"")) {
            value = value.mid(1, value.length() - 2);
        }

        // Remove the 'd' at the end if it exists (it is used by prospa to identify double precision
        if (value.endsWith('d') || value.endsWith('D')) {
            value.chop(1);
        }
        getParameters(key,value);
    }
    file.close();
    //calculate pixel dimensions
    dRead = fovRead*overSamplingFactor/nrPnts;
    dPhase1 = fovPhase1/nPhase1;
    dPhase2 = fovPhase2/nPhase2;

    //getAxesDirections();

    return true;
}

void MWdata::getParameters(const QString &key, const QString &value) {
    if (key == "90Amplitude") {
        amplitude90 = value.toDouble();
    } else if (key == "180Amplitude") {
        amplitude180 = value.toDouble();
    } else if (key == "accumulate") {
        accumulate = value;
    } else if (key == "acqTime") {
        acqTime = value.toDouble();
    } else if (key == "autoPhase") {
        autoPhase = value;
    } else if (key == "b1Freq") {
        b1Freq = value.toDouble();
    } else if (key == "bandwidth") {
        bandwidth = value.toDouble();
    } else if (key == "circWindow") {
        circWindow = value;
    } else if (key == "dataDirectory") {
        dataDirectory = value;
    } else if (key == "dwellTime") {
        dwellTime = value.toDouble();
    } else if (key == "echoTime") {
        echoTime = value.toDouble();
    } else if (key == "etLength") {
        etLength = value.toInt();
    } else if (key == "experiment") {
        experiment = value;
    } else if (key == "expName") {
        expName = value;
    } else if (key == "expNr") {
        expNr = value.toInt();
    } else if (key == "filter") {
        filter = value;
    } else if (key == "filterType") {
        filterType = value;
    } else if (key == "flatFilter") {
        flatFilter = value;
    } else if (key == "FOVphase1") {
        fovPhase1 = value.toDouble();
    } else if (key == "FOVphase2") {
        fovPhase2 = value.toDouble();
    } else if (key == "FOVread") {
        fovRead = value.toDouble();
    } else if (key == "halfFourier") {
        halfFourier = value;
    } else if (key == "hfFactor") {
        hfFactor = value.toDouble();
    } else if (key == "incExpNr") {
        incExpNr = value;
    } else if (key == "kTraject") {
        kTraject = value;
    } else if (key == "nDummies") {
        nDummies = value.toInt();
    } else if (key == "nPhase1") {
        nPhase1 = value.toInt();
    } else if (key == "nPhase2") {
        nPhase2 = value.toInt();
    } else if (key == "nrPnts") {
        nrPnts = value.toInt();
    } else if (key == "nrScans") {
        nrScans = value.toInt();
    } else if (key == "overSampling") {
        overSampling = value;
        if (value=="yes") overSamplingFactor = 2;
    } else if (key == "plane") {
        plane = value;
        readDir=plane[0];
        phase1Dir=plane[1];
        if (!plane.contains('x')) phase2Dir='x';
        if (!plane.contains('y')) phase2Dir='y';
        if (!plane.contains('z')) phase2Dir='z';

        //plane[0] is the read direction which is the 3rd index because pixelData[Phase2][Phase1][read]
        if (readDir == 'x') axisDirection[0]="IS"; //'x' in the scanner frame is head-foot
        if (readDir == 'y') axisDirection[0]="PA"; //'y' in the scanner frame is anterior-posterior
        if (readDir == 'z') axisDirection[0]="RL"; //'z' in the scanner frame is left-right

        //plane[1] is the Phase1 direction which is 2nd index
        if (phase1Dir == 'x') axisDirection[1]="IS";
        if (phase1Dir == 'y') axisDirection[1]="PA";
        if (phase1Dir == 'z') axisDirection[1]="RL";

        //the letter not appearing in plane is the Phase2 direction
        if (phase2Dir=='x') axisDirection[2]="IS";
        if (phase2Dir=='y') axisDirection[2]="PA";
        if (phase2Dir=='z') axisDirection[2]="RL";
    } else if (key == "position") {
        // need to implement conversion from QString to QVector<int>
        // This is just a placeholder
        position = QVector<int>();
    } else if (key == "pulseLength") {
        pulseLength = value.toDouble();
    } else if (key == "rampTime") {
        rampTime = value.toDouble();
    } else if (key == "read180Amp") {
        read180Amp = value;
    } else if (key == "repTime") {
        repTime = value.toDouble();
    } else if (key == "rxGain") {
        rxGain = value.toDouble();
    } else if (key == "rxPhase") {
        rxPhase = value.toDouble();
    } else if (key == "saveData") {
        saveData = value;
    } else if (key == "timeMag") {
        timeMag = value;
    } else if (key == "usePhaseCycle") {
        usePhaseCycle = value;
    } else if (key == "windowSize") {
        windowSize = value;
    }
}

ComplexVector4D MWdata::readComplexData4D() {
    QFile file(dataFile);

    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(nullptr, "File Open Error", "Unable to open file: " + dataFile);
        throw std::out_of_range("Index out of range when requesting 3D volume from 4D stack");
    }
    
    // Get the total file size
    qint64 fileSize = file.size();
    
    // Skip the header (32 bytes)
    file.seek(32);
    
    // Calculate the remaining data size
    qint64 dataSize = fileSize - 32;
    
    // Calculate the size of each complex number (real + imag = 2 floats = 8 bytes)
    int complexSize = 8;
    
    // Calculate the number of t-steps
    tDim = dataSize / (nrPnts * nPhase1 * nPhase2 * complexSize);
    
    ComplexVector4D data(nPhase2, ComplexVector3D(nPhase1, ComplexVector2D(nrPnts, QVector<Complex>(tDim))));

    QDataStream in(&file);
    in.setFloatingPointPrecision(QDataStream::SinglePrecision);
    in.setByteOrder(QDataStream::LittleEndian);

    //gradient polarity needs to be taken into account
    //start off assuming no gradient flips
    bool reverseX = false;
    bool reverseY = false;
    bool reverseZ = false;
    int xOut, yOut, zOut;

    //change if flips are needed
    if (flipSettings.flipIS == true) {
        if (axisDirection[0]=="IS") reverseX = true;
        if (axisDirection[1]=="IS") reverseY = true;
        if (axisDirection[2]=="IS") reverseZ = true;
    }

    if (flipSettings.flipPA == true) {
        if (axisDirection[0]=="PA") reverseX = true;
        if (axisDirection[1]=="PA") reverseY = true;
        if (axisDirection[2]=="PA") reverseZ = true;
    }

    if (flipSettings.flipRL == true) {
        if (axisDirection[0]=="RL") reverseX = true;
        if (axisDirection[1]=="RL") reverseY = true;
        if (axisDirection[2]=="RL") reverseZ = true;
    }


    //read in the stream data with appropriate flips
    for (int t = 0; t < tDim; ++t) {
        for (int z = 0; z < nPhase2; ++z) {
            if (reverseZ) zOut = nPhase2 - 1 - z; else zOut = z; //flip the z-direction if needed
            for (int y = 0; y < nPhase1; ++y) {
                if (reverseY) yOut = nPhase1 - 1 - y; else yOut = y;//flip the y-direction if needed
                for (int x = 0; x < nrPnts; ++x) {
                    if (reverseX) xOut = nrPnts - 1 - x;  else xOut = x; //flip the x-direction if needed
                    float realPartFloat;
                    float imagPartFloat;
                    in >> realPartFloat >> imagPartFloat;
                    double realPart = static_cast<double>(realPartFloat);
                    double imagPart = static_cast<double>(imagPartFloat);
                    data[zOut][yOut][xOut][t] = Complex(realPart, imagPart);
                }
            }
        }
    }

    file.close();
    return data;
}

TrajectoryMatrix MWdata::readTrajectory2D() {
    TrajectoryMatrix trajectory(nPhase1, QVector<int>(nPhase2));
    QFile file(trajectoryFile);
    if (!file.open(QIODevice::ReadOnly)) {
        QMessageBox::critical(nullptr, "File Open Error", "Unable to open file: " + trajectoryFile);
        throw std::out_of_range("Problem with trajectory");
    }

    //need to work out header size for trajectory.2d
    // Skip the header (32 bytes)
    file.seek(32);

    QDataStream in(&file);
    in.setFloatingPointPrecision(QDataStream::SinglePrecision);
    in.setByteOrder(QDataStream::LittleEndian);
    for (int z = 0; z < nPhase1; ++z) {
        for (int y = 0; y < nrPnts; ++y) {
            float fvalue;
            in >> fvalue;
            int dvalue = static_cast<int>(fvalue);
            trajectory[y][z] = dvalue;
        }
    }
    return trajectory;
}


ComplexVector4D MWdata::reorderKspace4D(const ComplexVector4D& data) {
    ComplexVector4D reorderedData(nPhase2, ComplexVector3D(nPhase1, ComplexVector2D(nrPnts, QVector<Complex>(tDim))));

    //read in the trajectory file
    TrajectoryMatrix trajectory = readTrajectory2D();

    //now reorder the data
    for (int t=0; t < tDim; ++t) {
        for (int z = 0; z < nPhase2; ++z) {
            for (int y = 0; y < nPhase1; ++y) {
                for (int x = 0; x < nrPnts; ++x) {
                    int index = trajectory[y][z];
                    int reorderedZ = index / (nPhase1 * nrPnts);
                    int reorderedY = (index % (nPhase1 * nrPnts)) / nrPnts;
                    int reorderedX = index % nrPnts;
                    reorderedData[reorderedZ][reorderedY][reorderedX][t] = data[z][y][x][t];
                }
            }
        }
    }

    return reorderedData;
}

//take the magnitude of the data
RealVector3D MWdata::calculateMagnitude(const ComplexVector3D& data)
{
    int nx = nrPnts;
    int ny = nPhase1;
    int nz = nPhase2;

    RealVector3D magnitudeData(nx, QVector<QVector<double>>(ny, QVector<double>(nz)));

    //data will need to be flipped in each dimension to match nii convention
    // UNLESS x direction (along bore) is in phase1dir or phase2dir, then don't flip that dimension

    for (int z = 0; z < nz; ++z) {
        for (int y = 0; y < ny; ++y) {
            for (int x = 0; x < nx; ++x) {
                //magnitudeData[x][y][z] = std::abs(data[z][ny-1-y][nx-1-x]); //indexing is like this to match the nii indexing
                if (phase1Dir=='x') magnitudeData[x][y][z] = std::abs(data[nz-1-z][y][nx-1-x]); //flip all axes except phase1Dir
                else if (phase2Dir=='x') magnitudeData[x][y][z] = std::abs(data[z][ny-1-y][nx-1-x]); //flip all axes except phase2Dir
                else magnitudeData[x][y][z] = std::abs(data[nz-1-z][ny-1-y][nx-1-x]); //flip all axes
            }
        }
    }

    return magnitudeData;
}

//calculate the phase of the complex data
RealVector3D MWdata::calculatePhase(const ComplexVector3D& data)
{
    //use std::arg to work out the phase angle (rad) of a complex element

    int nx = nrPnts;
    int ny = nPhase1;
    int nz = nPhase2;
    RealVector3D phaseData(nx, QVector<QVector<double>>(ny, QVector<double>(nz)));

    //data will need to be flipped in each dimension to match nii convention
    // UNLESS x direction (along bore) is in phase1dir or phase2dir, then don't flip that dimension

    for (int z = 0; z < nz; ++z) {
        for (int y = 0; y < ny; ++y) {
            for (int x = 0; x < nx; ++x) {
                if (phase1Dir=='x') phaseData[x][y][z] = std::arg(data[nz-1-z][y][nx-1-x]); //flip all axes except phase1Dir
                else if (phase2Dir=='x') phaseData[x][y][z] = std::arg(data[z][ny-1-y][nx-1-x]); //flip all axes except phase2Dir
                else phaseData[x][y][z] = std::arg(data[nz-1-z][ny-1-y][nx-1-x]); //flip all axes
            }
        }
    }

    return phaseData;
}

void MWdata::calculateMinMax4D(const RealVector4D& data) {
    imageMinValue = std::numeric_limits<double>::max();
    imageMaxValue = std::numeric_limits<double>::min();

    int nt = data[0][0][0].size();
    int nx = data[0][0].size();
    int ny = data[0].size();
    int nz = data.size();

    for (int t = 0; t < nt; ++t) {
        for (int z = 0; z < nz; ++z) {
            for (int y = 0; y < ny; ++y) {
                for (int x = 0; x < nx; ++x) {
                    if (data[z][y][x][t] < imageMinValue) imageMinValue=data[z][y][x][t];
                    if (data[z][y][x][t] > imageMaxValue) imageMaxValue=data[z][y][x][t];
                }
            }
        }
    }
}



ComplexVector3D MWdata::extractVolume(const ComplexVector4D &data4D, int Dim1, int Dim2, int Dim3, int Dim4) {
    ComplexVector3D data3D(Dim3, ComplexVector2D(Dim2, QVector<Complex>(Dim1)));
    for (int z = 0; z < Dim3; ++z) {
        for (int y = 0; y < Dim2; ++y) {
            for (int x = 0; x < Dim1; ++x) {
                data3D[z][y][x]=data4D[z][y][x][Dim4];
            }
        }
    }
    return data3D;
}

RealVector3D MWdata::extractVolume(const RealVector4D &data4D, int Dim1, int Dim2, int Dim3, int Dim4) {
    RealVector3D data3D(Dim1, RealVector2D(Dim2, QVector<double>(Dim3)));
    for (int x = 0; x < Dim1; ++x) {
        for (int y = 0; y < Dim2; ++y) {
            for (int z = 0; z < Dim3; ++z) {
                data3D[x][y][z]=data4D[x][y][z][Dim4];
            }
        }
    }
    return data3D;
}

void MWdata::compileVolume4D(ComplexVector4D &data4D, int Dim1, int Dim2, int Dim3, int Dim4, const ComplexVector3D &data3D) {
    // Ensure the last dimension is properly sized
    for (int z = 0; z < Dim3; ++z) {
        for (int y = 0; y < Dim2; ++y) {
            for (int x = 0; x < Dim1; ++x) {
                if (data4D[z][y][x].size() < Dim4 + 1) {
                    data4D[z][y][x].resize(Dim4 + 1);
                }
                data4D[z][y][x][Dim4] = data3D[z][y][x];
            }
        }
    }
}


void MWdata::compileVolume4D(RealVector4D &data4D, int Dim1, int Dim2, int Dim3, int Dim4, const RealVector3D &data3D){
    if (data4D.size() < Dim1) {
        data4D.resize(Dim1);
    }
    for (int x = 0; x < Dim1; ++x) {
        if (data4D[x].size() < Dim2) {
            data4D[x].resize(Dim2);
        }
        for (int y = 0; y < Dim2; ++y) {
            if (data4D[x][y].size() < Dim3) {
                data4D[x][y].resize(Dim3);
            }
            for (int z = 0; z < Dim3; ++z) {
                if (data4D[x][y][z].size() < Dim4 + 1) {
                    data4D[x][y][z].resize(Dim4 + 1);
                }
                data4D[x][y][z][Dim4] = data3D[x][y][z];
            }
        }
    }
}

void MWdata::ensure4DContainersSized(int nx, int ny, int nz, int nt) {
    // magnitudeKspace4D: [X][Y][Z][T]
    magnitudeKspace4D.resize(nx);
    for (int x = 0; x < nx; ++x) {
        magnitudeKspace4D[x].resize(ny);
        for (int y = 0; y < ny; ++y) {
            magnitudeKspace4D[x][y].resize(nz);
            for (int z = 0; z < nz; ++z) {
                if (magnitudeKspace4D[x][y][z].size() < nt) magnitudeKspace4D[x][y][z].resize(nt);
            }
        }
    }

    // magnitudeImage4D: [X][Y][Z][T]
    magnitudeImage4D.resize(nx);
    for (int x = 0; x < nx; ++x) {
        magnitudeImage4D[x].resize(ny);
        for (int y = 0; y < ny; ++y) {
            magnitudeImage4D[x][y].resize(nz);
            for (int z = 0; z < nz; ++z) {
                if (magnitudeImage4D[x][y][z].size() < nt) magnitudeImage4D[x][y][z].resize(nt);
            }
        }
    }

    // phaseImage4D: [X][Y][Z][T]
    phaseImage4D.resize(nx);
    for (int x = 0; x < nx; ++x) {
        phaseImage4D[x].resize(ny);
        for (int y = 0; y < ny; ++y) {
            phaseImage4D[x][y].resize(nz);
            for (int z = 0; z < nz; ++z) {
                if (phaseImage4D[x][y][z].size() < nt) phaseImage4D[x][y][z].resize(nt);
            }
        }
    }

    // imageData4D: complex [Z][Y][X][T]
    imageData4D.resize(nz);
    for (int z = 0; z < nz; ++z) {
        imageData4D[z].resize(ny);
        for (int y = 0; y < ny; ++y) {
            imageData4D[z][y].resize(nx);
            for (int x = 0; x < nx; ++x) {
                if (imageData4D[z][y][x].size() < nt) imageData4D[z][y][x].resize(nt);
            }
        }
    }
}

void MWdata::wrapDimension4D(int dim, int shift)
{
    int delta; //this is differnece between the required PE shift (shift) differs from the current shifted amount (dimXshift)

    if (dim < 0 || dim > 2)
        throw std::out_of_range("Invalid dimension");

    int nx = nrPntsRecon;
    int ny = nPhase1;
    int nz = nPhase2;

    auto rotateDimension = [&](auto &vec) {
        std::rotate(vec.begin(), vec.begin() + delta, vec.end());
    };

    if (dim == 0) {
        delta = shift - dim0shift;
        if (delta == 0) return;
        if (delta < 0) delta = nx + delta;
        rotateDimension(magnitudeImage4D);
        rotateDimension(phaseImage4D);
        dim0shift = shift;
    }
    else if (dim == 1){
        delta = shift - dim1shift;
        if (delta == 0) return;
        if (delta < 0) delta = ny + delta;
        for (auto &d1vec : magnitudeImage4D)
            rotateDimension(d1vec);
        for (auto &d1vec : phaseImage4D)
            rotateDimension(d1vec);
        dim1shift = shift;
    }
    else if (dim == 2){
        delta = shift - dim2shift;
        if (delta == 0) return;
        if (delta < 0) delta = nz + delta;
        for (auto &d1vec : magnitudeImage4D)
            for (auto &d2vec : d1vec)
                rotateDimension(d2vec);
        for (auto &d1vec : phaseImage4D)
            for (auto &d2vec : d1vec)
                rotateDimension(d2vec);
        dim2shift = shift;
    }

    //now update the current volume
    set3Dvolume(tvol);
}

