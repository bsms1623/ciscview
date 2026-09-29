#ifndef NIFTIIMAGE_H
#define NIFTIIMAGE_H

#include <nifti1_io.h>

#include <QImage>
#include <QPixmap>
#include <QVector>

typedef QVector<QVector<QVector<QVector<double>>>> RealVector4D;

class NiftiImage {
private:
    double minValue; //the minimum value in the pixel array
    double maxValue; //the max value in pixel array
    template <typename T>
    void convertToDouble(T* data, RealVector4D& pixelValue, nifti_image* img);
    void getAxesDirections();

public:
    nifti_image* img;  // Pointer to the NIfTI image data
    RealVector4D pixelData; // New member to hold the pixel data as double
    NiftiImage();  // Constructor that initializes img to nullptr
    ~NiftiImage();  // Destructor that frees the memory for the image

    // Method to load a NIfTI image from a file
    void loadImage(const QString& filename);

    // Method to save the current image to a file
    void saveImage(const QString& filename);

    //retrieve min and max values
    double getMinValue() const;
    double getMaxValue() const;
    QVector<QString> axisDirection;
};

#endif // NIFTIIMAGE_H
