#include <QVector>
#include <QtMath>

typedef QVector<QVector<double>> RealVector2D;
typedef QVector<QVector<QVector<double>>> RealVector3D;
typedef QVector<QVector<QVector<QVector<double>>>> RealVector4D;

// Define the axis enum
enum Axis { X, Y, Z };

//this is iterative and very slow
void gaussian_smooth_3d(double pixelDim[3], RealVector3D& input, double sigma) {
    // Calculate kernel size based on sigma
    double kernelRadius_mm[3];
    int kernelRadius[3];
    int kernelSize[3];

    //kernel sizes need to be positive - so guard against negative FOVs
    pixelDim[0]=fabs(pixelDim[0]); pixelDim[1]=fabs(pixelDim[1]); pixelDim[2]=fabs(pixelDim[2]);
    sigma=fabs(sigma);

    for (int i=0; i<3; i++) {
        kernelRadius_mm[i]=3.0*sigma;
        kernelRadius[i]=(int)ceil(kernelRadius_mm[i]/pixelDim[i]);
        kernelSize[i]= 2*kernelRadius[i]+1;
    }

    int x_idx, y_idx, z_idx;
    //image sizes
    const int nx = input.size();
    const int ny = input[0].size();
    const int nz = input[0][0].size();

    // Create a 3D Gaussian kernel
    RealVector3D kernel(kernelSize[X], RealVector2D(kernelSize[Y], QVector<double>(kernelSize[Z])));

    // Create a deep copy of the input to avoid modifying the original data
    RealVector3D temp3D = input;

    double normalizationFactor = 0.0;
    for (int kx = -kernelRadius[X]; kx <= kernelRadius[X]; ++kx) {
        double muX=kx*pixelDim[X];
        for (int ky = -kernelRadius[Y]; ky <= kernelRadius[Y]; ++ky) {
            double muY=ky*pixelDim[Y];
            for (int kz = -kernelRadius[Z]; kz <= kernelRadius[Z]; ++kz) {
                double muZ=kz*pixelDim[Z];
                double weight = exp(-(muX * muX + muY * muY + muZ * muZ) / (2 * sigma * sigma)) / pow(sigma * sqrt(2 * M_PI), 3);
                kernel[kx + kernelRadius[X]][ky + kernelRadius[Y]][kz + kernelRadius[Z]] = weight;
                normalizationFactor += weight;
            }
        }
    }

    // Normalize the kernel weights
    for (int x = 0; x < kernelSize[X]; ++x) {
        for (int y = 0; y < kernelSize[Y]; ++y) {
            for (int z = 0; z < kernelSize[Z]; ++z) {
                kernel[x][y][z] /= normalizationFactor;
            }
        }
    }

    // Iterate through the 3D volume
    for (int x = 0; x < nx ; ++x) {
        for (int y = 0; y < ny; ++y) {
            for (int z = 0; z < nz; ++z) {
                double sum = 0.0;
                for (int kx = -kernelRadius[X]; kx <= kernelRadius[X]; ++kx) {
                    for (int ky = -kernelRadius[Y]; ky <= kernelRadius[Y]; ++ky) {
                        for (int kz = -kernelRadius[Z]; kz <= kernelRadius[Z]; ++kz) {
                            x_idx=x+kx; y_idx=y+ky; z_idx=z+kz;
                            if (x_idx<0 || x_idx>=nx) continue;
                            if (y_idx>=ny) y_idx=y_idx-ny; //wrap smoothing in this phase1 dim
                            if (y_idx < 0) y_idx=y_idx+ny;
                            if (z_idx >= nz) z_idx=z_idx-nz; //wrap smoothing in this phase2 dim
                            if (z_idx < 0) z_idx=z_idx+nz;
                            sum += temp3D[x_idx][y_idx][z_idx] * kernel[kx + kernelRadius[X]][ky + kernelRadius[Y]][kz + kernelRadius[Z]];
                        }
                    }
                }
                input[x][y][z] = sum;
            }
        }
    }
}


//this smoothing approach is quicker
void gaussian_smooth_3d_separable(double pixelDim[3], RealVector3D& input, double sigma) {

    //kernel sizes need to be positive - so guard against negative FOVs
    pixelDim[0]=fabs(pixelDim[0]); pixelDim[1]=fabs(pixelDim[1]); pixelDim[2]=fabs(pixelDim[2]);
    sigma=fabs(sigma);

    // Calculate kernel size based on sigma

    //here we determine the size of the kernel. 99.7% of gaussian lies within a +/-3s.d. window
    double kernelRadius_mm = 3.0 * sigma;

    //image sizes
    const int nx = input.size();
    const int ny = input[0].size();
    const int nz = input[0][0].size();

    // Apply 1D Gaussian filter along X-axis
    {
        //calculate the kernel in the x-direction
        int kernelRadius = (int)ceil(kernelRadius_mm/pixelDim[X]);
        int kernelSize = 2*kernelRadius+1; //num of pixels in kernel
        QVector<double> kernel1D(kernelSize);
        double normalizationFactor=0.0;

        for (int i = -kernelRadius; i <= kernelRadius; ++i) {
            double mu = (double)i * pixelDim[X];
            double weight = exp(-(mu * mu) / (2 * sigma * sigma)) / (sigma * sqrt(2 * M_PI));
            kernel1D[i + kernelRadius] = weight;
            normalizationFactor += weight;
        }
        for (int i = 0; i < kernelSize; ++i) {
            kernel1D[i] /= normalizationFactor;
        }

        //apply kernel to data
        for (int z = 0; z < nz; ++z) {
            for (int y = 0; y < ny; ++y) {
                for (int x = 0; x < nx; ++x) {
                    double sum = 0.0;
                    for (int kx = -kernelRadius; kx <= kernelRadius; ++kx) {
                        int x_idx = x + kx;
                        if (x_idx >= 0 && x_idx < nx) {
                            sum += input[x_idx][y][z] * kernel1D[kx + kernelRadius];
                        }
                    }
                    input[x][y][z] = sum;
                }
            }
        }
    }

    // Apply 1D Gaussian filter along Y-axis
    {
        //calculate the kernel in the Y-direction
        int kernelRadius = (int)ceil(kernelRadius_mm/pixelDim[Y]);
        int kernelSize = 2*kernelRadius+1; //num of pixels in kernel
        QVector<double> kernel1D(kernelSize);
        double normalizationFactor=0.0;

        for (int i = -kernelRadius; i <= kernelRadius; ++i) {
            double mu = (double)i * pixelDim[Y];
            double weight = exp(-(mu * mu) / (2 * sigma * sigma)) / (sigma * sqrt(2 * M_PI));
            kernel1D[i + kernelRadius] = weight;
            normalizationFactor += weight;
        }
        for (int i = 0; i < kernelSize; ++i) {
            kernel1D[i] /= normalizationFactor;
        }

        //apply kernel to data
        for (int z = 0; z < nz; ++z) {
            for (int x = 0; x < nx; ++x) {
                for (int y = 0; y < ny; ++y) {
                    double sum = 0.0;
                    for (int ky = -kernelRadius; ky <= kernelRadius; ++ky) {
                        int y_idx = y + ky;
                        if (y_idx < 0) y_idx=y_idx+ny;
                        if (y_idx >= ny) y_idx=y_idx-ny; //wrap smoothing in this phase1 dim
                        if (y_idx>-0 && y_idx<ny) //in case kernel is bigger than ny
                            sum += input[x][y_idx][z] * kernel1D[ky + kernelRadius];
                    }
                    input[x][y][z] = sum;
                }
            }
        }
    }

    // Apply 1D Gaussian filter along Z-axis
    {
        //calculate the kernel in the Z-direction
        int kernelRadius = (int)ceil(kernelRadius_mm/pixelDim[Z]);
        int kernelSize = 2*kernelRadius+1; //num of pixels in kernel
        QVector<double> kernel1D(kernelSize);
        double normalizationFactor=0.0;

        for (int i = -kernelRadius; i <= kernelRadius; ++i) {
            double mu = (double)i * pixelDim[Z];
            double weight = exp(-(mu * mu) / (2 * sigma * sigma)) / (sigma * sqrt(2 * M_PI));
            kernel1D[i + kernelRadius] = weight;
            normalizationFactor += weight;
        }
        for (int i = 0; i < kernelSize; ++i) {
            kernel1D[i] /= normalizationFactor;
        }

        //apply kernel to data
        for (int x = 0; x < nx; ++x) {
            for (int y = 0; y < ny; ++y) {
                for (int z = 0; z < nz; ++z) {
                    double sum = 0.0;
                    for (int kz = -kernelRadius; kz <= kernelRadius; ++kz) {
                        int z_idx = z + kz;
                        if (z_idx < 0) z_idx=z_idx+nz;
                        if (z_idx >= nz) z_idx=z_idx-nz; //wrap smoothing in this phase2 dim
                        if (z_idx>=0 && z_idx<nz) //in case kernel is bigger than nz
                            sum += input[x][y][z_idx] * kernel1D[kz + kernelRadius];
                    }
                    input[x][y][z] = sum;
                }
            }
        }
    }
}

RealVector3D extractVolume(const RealVector4D &data4D, int Dim1, int Dim2, int Dim3, int Dim4) {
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


void compileVolume4D(RealVector4D &data4D, int Dim1, int Dim2, int Dim3, int Dim4, const RealVector3D &data3D){
    for (int x = 0; x < Dim1; ++x) {
        for (int y = 0; y < Dim2; ++y) {
            for (int z = 0; z < Dim3; ++z) {
                data4D[x][y][z][Dim4] = data3D[x][y][z];
            }
        }
    }
}

void ApplySmoothing4D(double pixelDim[3], RealVector4D &data4D, double sigma, int type) {    
        const int nx = data4D.size();
        const int ny = data4D[0].size();
        const int nz = data4D[0][0].size();
        const int nt = data4D[0][0][0].size();

        if (sigma==0) return; //no smoothing

        //loop over all 3D volumes in 4D set and smooth
        for (int t=0; t<nt; ++t) {
            RealVector3D data3D=extractVolume(data4D,nx,ny,nz,t);
            if (type==0) gaussian_smooth_3d_separable(pixelDim,data3D,sigma);
            if (type==1) gaussian_smooth_3d(pixelDim,data3D,sigma);
            compileVolume4D(data4D,nx,ny,nz,t,data3D);
        }
}
