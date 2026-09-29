#include "mwdata.h"
#include <gsl/gsl_complex.h>
#include <gsl/gsl_fft_complex.h>
#include <QDebug>
#include <QList>
#include <algorithm>


//--------------shift half code for complex data
QList<std::complex<double>> fftshift(const QList<std::complex<double>>& x) {
    QList<std::complex<double>> y = x;
    int N = x.size();
    std::rotate(y.begin(), y.begin() + N/2, y.end());
    return y;
}

ComplexVector3D fftshift3D(const ComplexVector3D& x) {
    ComplexVector3D y = x;
    // Shift along z-dimension
    for (int j = 0; j < y[0].size(); ++j) {
        for (int k = 0; k < y[0][0].size(); ++k) {
            QList<std::complex<double>> temp;
            for (int i = 0; i < y.size(); ++i) {
                temp.push_back(y[i][j][k]);
            }
            temp = fftshift(temp);
            for (int i = 0; i < y.size(); ++i) {
                y[i][j][k] = temp[i];
            }
        }
    }
    // Shift along y-dimension
    for (int i = 0; i < y.size(); ++i) {
        for (int k = 0; k < y[0][0].size(); ++k) {
            QList<std::complex<double>> temp;
            for (int j = 0; j < y[0].size(); ++j) {
                temp.push_back(y[i][j][k]);
            }
            temp = fftshift(temp);
            for (int j = 0; j < y[0].size(); ++j) {
                y[i][j][k] = temp[j];
            }
        }
    }
    // Shift along x-dimension
    for (int i = 0; i < y.size(); ++i) {
        for (int j = 0; j < y[0].size(); ++j) {
            y[i][j] = fftshift(y[i][j]);
        }
    }
    return y;
}

//--------------shift half code for read data
QList<double> fftshift(const QList<double>& x) {
    QList<double> y = x;
    int N = x.size();
    std::rotate(y.begin(), y.begin() + N/2, y.end());
    return y;
}

RealVector3D fftshift3D(const RealVector3D& x) {
    RealVector3D y = x;
    // Shift along z-dimension
    for (int j = 0; j < y[0].size(); ++j) {
        for (int k = 0; k < y[0][0].size(); ++k) {
            QList<double> temp;
            for (int i = 0; i < y.size(); ++i) {
                temp.push_back(y[i][j][k]);
            }
            temp = fftshift(temp);
            for (int i = 0; i < y.size(); ++i) {
                y[i][j][k] = temp[i];
            }
        }
    }
    // Shift along y-dimension
    for (int i = 0; i < y.size(); ++i) {
        for (int k = 0; k < y[0][0].size(); ++k) {
            QList<double> temp;
            for (int j = 0; j < y[0].size(); ++j) {
                temp.push_back(y[i][j][k]);
            }
            temp = fftshift(temp);
            for (int j = 0; j < y[0].size(); ++j) {
                y[i][j][k] = temp[j];
            }
        }
    }
    // Shift along x-dimension
    for (int i = 0; i < y.size(); ++i) {
        for (int j = 0; j < y[0].size(); ++j) {
            y[i][j] = fftshift(y[i][j]);
        }
    }
    return y;
}
//----------------------------------------------

// Function to perform 1D FFT
void fft1D(QVector<std::complex<double>>& data1D) {
    int N = data1D.size();
    gsl_complex_packed_array data = new double[2 * N];
    for (int i = 0; i < N; ++i) {
        data[2*i] = std::real(data1D[i]);
        data[2*i+1] = std::imag(data1D[i]);
    }
    gsl_fft_complex_wavetable * wavetable;
    gsl_fft_complex_workspace * workspace;
    wavetable = gsl_fft_complex_wavetable_alloc(N);
    workspace = gsl_fft_complex_workspace_alloc(N);
    gsl_fft_complex_forward(data, 1, N, wavetable, workspace);
    for (int i = 0; i < N; ++i) {
        data1D[i] = std::complex<double>(data[2*i], data[2*i+1]);
    }
    delete[] data;
    gsl_fft_complex_wavetable_free(wavetable);
    gsl_fft_complex_workspace_free(workspace);
}

ComplexVector3D fft3D(const ComplexVector3D& inputData) {
    ComplexVector3D data = inputData; // Create a copy of the input data so it is unchanged

    // Perform FFT along x-dimension
    for (int i = 0; i < data.size(); ++i) {
        for (int j = 0; j < data[0].size(); ++j) {
            fft1D(data[i][j]);
        }
    }

    // Perform FFT along y-dimension
    for (int i = 0; i < data.size(); ++i) {
        for (int k = 0; k < data[0][0].size(); ++k) {
            QVector<std::complex<double>> temp(data[0].size());
            for (int j = 0; j < data[0].size(); ++j) {
                temp[j] = data[i][j][k];
            }
            fft1D(temp);
            for (int j = 0; j < data[0].size(); ++j) {
                data[i][j][k] = temp[j];
            }
        }
    }

    // Perform FFT along z-dimension
    for (int j = 0; j < data[0].size(); ++j) {
        for (int k = 0; k < data[0][0].size(); ++k) {
            QVector<std::complex<double>> temp(data.size());
            for (int i = 0; i < data.size(); ++i) {
                temp[i] = data[i][j][k];
            }
            fft1D(temp);
            for (int i = 0; i < data.size(); ++i) {
                data[i][j][k] = temp[i];
            }
        }
    }

    return data; // Return the transformed data
}

