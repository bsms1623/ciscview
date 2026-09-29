#ifndef MWDATA_H
#define MWDATA_H

#include <QFile> //file reading
#include <QTextStream> //file reading
#include <QStringList> //split into key-value
#include <QVector>
#include <complex>
#include <QMessageBox>

//i've defined some new data types because they're complicated
typedef QVector<QVector<int>> TrajectoryMatrix;
typedef std::complex<double> Complex;

typedef QVector<QVector<std::complex<double>>> ComplexVector2D;
typedef QVector<QVector<QVector<std::complex<double>>>> ComplexVector3D;
typedef QVector<QVector<QVector<QVector<std::complex<double>>>>> ComplexVector4D;

typedef QVector<QVector<double>> RealVector2D;
typedef QVector<QVector<QVector<double>>> RealVector3D;
typedef QVector<QVector<QVector<QVector<double>>>> RealVector4D;

struct FlipSettings {
    bool flipIS;
    bool flipPA;
    bool flipRL;
};


class MWdata  {
public:
    MWdata();
    ~MWdata();

    // Member variables
    double amplitude90;
    double amplitude180;
    QString accumulate;
    double acqTime;
    QString autoPhase;
    double b1Freq;
    double bandwidth;
    QString circWindow;
    QString dataDirectory;
    double dwellTime;
    double echoTime;
    int etLength;
    QString experiment;
    QString expName;
    int expNr;
    QString filter;
    QString filterType;
    QString flatFilter;
    double fovPhase1;
    double fovPhase2;
    double fovRead;
    QString halfFourier;
    double hfFactor;
    QString incExpNr;
    QString kTraject;
    int nDummies;
    int nPhase1;
    int nPhase2;
    int nrPnts;
    int nrPntsRecon;
    int nrScans;
    int tDim;
    QString overSampling;
    int overSamplingFactor=1;
    QString plane;
    QVector<int> position;
    double pulseLength;
    double rampTime;
    QString read180Amp;
    double repTime;
    double rxGain;
    double rxPhase;
    QString saveData;
    QString timeMag;
    QString usePhaseCycle;
    QString windowSize;
    QChar readDir, phase1Dir, phase2Dir;
    double imageMinValue;
    double imageMaxValue;
    double dRead, dPhase1, dPhase2; //pixel dimensions
    QVector<QString> axisDirection;
    ComplexVector3D kspaceReordered;
    RealVector3D magnitudeImage;
    RealVector3D phaseImage;
    RealVector3D magnitudeKspace;
    int dim0shift=0;
    int dim1shift=0;
    int dim2shift=0;

    int tvol; //the current volume number shown in magnitudeImage

    // Legacy field name kept for compatibility.
    // Contains FFT-input k-space in internal [phase2][phase1][read][time] layout.
    ComplexVector4D kspaceReordered4D;
    RealVector4D magnitudeImage4D;
    RealVector4D magnitudeKspace4D;
    RealVector4D phaseImage4D;

    // Note: plugins write directly into `kspaceReordered4D`. `regenerateImageSpace()`
    // reads from that buffer so no duplicate private buffer is required.

    void set3Dvolume(int t);
    void loadData4D(QString parameterFile, QString dataFile, QString trajectoryFile, FlipSettings flipSettings);
    void wrapDimension4D(int dim, int shift);
    void regenerateImageSpace(bool trimOversampling);
    // Ensure internal 4D containers are sized to at least the given dimensions.
    void ensure4DContainersSized(int nx, int ny, int nz, int nt);

private:
    QString parameterFile, dataFile, trajectoryFile;
    ComplexVector3D kspaceData;
    ComplexVector3D imageData;
    // private duplicate k-space buffer removed; use `kspaceReordered4D` instead
    // ComplexVector4D kspaceData4D;  // removed
    ComplexVector4D imageData4D;
    bool loadParameters();
    void getParameters(const QString &key, const QString &value);
    FlipSettings flipSettings;
    ComplexVector3D readComplexData3D();
    ComplexVector4D readComplexData4D();
    void calculateMinMax4D(const RealVector4D &data);
    ComplexVector4D reorderKspace4D(const ComplexVector4D &data);
    ComplexVector3D extractVolume(const ComplexVector4D &data4D, int Dim1, int Dim2, int Dim3, int Dim4);
    RealVector3D extractVolume(const RealVector4D &data4D, int Dim1, int Dim2, int Dim3, int Dim4);
    void compileVolume4D(RealVector4D &data4D, int Dim1, int Dim2, int Dim3, int Dim4, const RealVector3D &data3D);
    void compileVolume4D(ComplexVector4D &data4D, int Dim1, int Dim2, int Dim3, int Dim4, const ComplexVector3D &data3D);
    RealVector3D calculateMagnitude(const ComplexVector3D& data);

    TrajectoryMatrix readTrajectory2D();
    RealVector3D calculatePhase(const ComplexVector3D &data);

};

#endif // MWDATA_H
