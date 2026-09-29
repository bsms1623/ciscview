#include "niftiimage.h"
#include <stdexcept>
#include <QDebug>


template <typename T>
void NiftiImage::convertToDouble(T* data, RealVector4D& pixelValue, nifti_image* img) {
    // Initialize min and max values
    minValue = std::numeric_limits<double>::max();
    maxValue = std::numeric_limits<double>::min();

    for (int i = 0; i < img->nx; ++i) {
        for (int j = 0; j < img->ny; ++j) {
            for (int k = 0; k < img->nz; ++k) {
                for (int t=0; t < img->nt; ++t) {
                    int index = i + j * img->nx + k * img->nx * img->ny + t * img->nx * img->ny * img->nz;
                    pixelValue[i][j][k][t] = static_cast<double>(data[index]);
                    // Update min and max values
                    minValue = std::min(minValue, pixelValue[i][j][k][t]);
                    maxValue = std::max(maxValue, pixelValue[i][j][k][t]);
                }
            }
        }
    }
}

// Constructor: Initializes img to nullptr
NiftiImage::NiftiImage() : img(nullptr) {
    axisDirection = QVector<QString>(3); //this QVector holds the direction of x,y,z axes.
}

// Destructor: Frees the memory for the image if it exists
NiftiImage::~NiftiImage() {
    if (img) {
        if (img->fname) {
            free(img->fname);  // Free the memory allocated by strdup in saveImage
            img->fname = nullptr;  // Set the pointer to nullptr to avoid dangling pointer
        }
        nifti_image_free(img);
    }
}


// loadImage: Loads a NIfTI image from a file. If an image is already loaded,
// it frees the memory for that image before loading the new one.
// pixeldata is converted to double
void NiftiImage::loadImage(const QString& filename) {
    // If img is not null, an image has been loaded before
    if (img) {
        // Clear the old pixelData
        pixelData.clear();

        // Free the old nifti image
        nifti_image_free(img);
    }
    // Read in the new data
    img = nifti_image_read(filename.toStdString().c_str(), 1);
    if (!img) {
        throw std::runtime_error("Failed to open NIfTI file");
    }

    //make 3D images into 4D of time dimention size=1
    if (img->dim[0]==3) {
        img->dim[0]=4;
        img->dim[4]=1;
        img->nt=1;
        img->dt=0;
    }

    // Resize pixelData to match the dimensions of the image
    pixelData.resize(img->nx);
    for (int i = 0; i < img->nx; ++i) {
        pixelData[i].resize(img->ny);
        for (int j = 0; j < img->ny; ++j) {
            pixelData[i][j].resize(img->nz);
            for (int k=0; k < img->nz; ++k) {
                pixelData[i][j][k].resize(img->nt);
            }
        }
    }

    // Convert the pixel values to double
    switch (img->datatype) {
    case DT_INT8:
    case DT_UINT8: {
        uint8_t* data = static_cast<uint8_t*>(img->data);
        convertToDouble<uint8_t>(data, pixelData, img);
        break;
    }
    case DT_INT16:
    case DT_UINT16: {
        uint16_t* data = static_cast<uint16_t*>(img->data);
        convertToDouble<uint16_t>(data, pixelData, img);
        break;
    }
    case DT_INT32:
    case DT_UINT32: {
        uint32_t* data = static_cast<uint32_t*>(img->data);
        convertToDouble<uint32_t>(data, pixelData, img);
        break;
    }
    case DT_FLOAT32: {
        float* data = static_cast<float*>(img->data);
        convertToDouble<float>(data, pixelData, img);
        break;
    }
    case DT_FLOAT64: {
        double* data = static_cast<double*>(img->data);
        convertToDouble<double>(data, pixelData, img);
        break;
    }
    default:
        throw std::runtime_error("Unsupported data type");
    }

    //now get the axes directions
    getAxesDirections();
}

// saveImage: Saves the current image to a file.
void NiftiImage::saveImage(const QString& filename) {
    img->fname = strdup(filename.toStdString().c_str());
    nifti_image_write(img);
}

// Implement the getMinValue function
double NiftiImage::getMinValue() const {
    return minValue;
}

// Implement the getMaxValue function
double NiftiImage::getMaxValue() const {
    return maxValue;
}


void NiftiImage::getAxesDirections() {  
    int orient[3];

    nifti_mat44_to_orientation(img->qto_xyz,
                              &orient[0], &orient[1], &orient[2]);

    for (int i=0; i<3; i++) {
        if       (orient[i]==NIFTI_L2R) axisDirection[i] = "LR";
         else if (orient[i]==NIFTI_R2L) axisDirection[i] = "RL";
         else if (orient[i]==NIFTI_P2A) axisDirection[i] = "PA";
         else if (orient[i]==NIFTI_A2P) axisDirection[i] = "AP";
         else if (orient[i]==NIFTI_I2S) axisDirection[i] = "IS";
         else if (orient[i]==NIFTI_S2I) axisDirection[i] = "SI";
         else axisDirection[i] = "??";
    }
}

// Add the definitions for the other methods here...
