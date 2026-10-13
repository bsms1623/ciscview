#include "OrthogonalViews.h"

OrthogonalViews::OrthogonalViews(QObject* parent) : QObject(parent) {
    //the X view
    scene1 = new ClickableGraphicsScene();
    pixmapItem1 = new QGraphicsPixmapItem();
    scene1->setID(1); //this id is required to identify where the mouse click is coming from
    rowLineX = new QGraphicsLineItem(pixmapItem1); //parented to pixmapItem1 crosshair lines drawn over the pixmap
    colLineX = new QGraphicsLineItem(pixmapItem1); //parented to pixmapItem1 crosshair lines drawn over the pixmap

    //the Y view
    scene2 = new ClickableGraphicsScene();
    pixmapItem2 = new QGraphicsPixmapItem();
    scene2->setID(2); //this id is required to identify where the mouse click is coming from
    rowLineY = new QGraphicsLineItem(pixmapItem2); //parented to pixmapItem2 crosshair lines drawn over the pixmap
    colLineY = new QGraphicsLineItem(pixmapItem2); //parented to pixmapItem2 crosshair lines drawn over the pixmap

    //the Z view
    scene3 = new ClickableGraphicsScene();
    pixmapItem3 = new QGraphicsPixmapItem();
    scene3->setID(3); //this id is required to identify where the mouse click is coming from
    rowLineZ = new QGraphicsLineItem(pixmapItem3); //parented to pixmapItem3 crosshair lines drawn over the pixmap
    colLineZ = new QGraphicsLineItem(pixmapItem3); //parented to pixmapItem3 crosshair lines drawn over the pixmap
}

OrthogonalViews::~OrthogonalViews()
{
    // QGraphicsScene will delete its child items (QGraphicsPixmapItem and QGraphicsLineItem)
    delete scene1;  // Delete the QGraphicsScene object
    delete scene2;  // Delete the QGraphicsScene object
    delete scene3;  // Delete the QGraphicsScene object

    if (img8bit) {
        for (int i = 0; i < nx; ++i) {
            for (int j = 0; j < ny; ++j) {
                delete[] img8bit[i][j]; // Delete inner 2D arrays
            }
            delete[] img8bit[i]; // Delete outer 1D array
        }
        delete[] img8bit; // Delete outermost 1D array
        img8bit = nullptr; // Set pointer to null to avoid dangling pointer
    }
}

void OrthogonalViews::setViews(QGraphicsView *view1, QGraphicsView *view2, QGraphicsView *view3) {
    this->view1=view1; this->view2=view2; this->view3=view3;

    //this function does all the transform and scaling of the native pixmap to the QGraphicsView.
    //The pixmap is drawn at native scale and then scaled by the view transform.
    //This way we can turn off pixel smoothing and get a pixelated image which is what we want for MRI data.

    if (view1) {
        view1->setScene(scene1);
        scene1->addItem(pixmapItem1); //add an pixmap holder for the slice
        view1->setRenderHint(QPainter::SmoothPixmapTransform, false); //turn off pixel smoothing
        view1->setRenderHint(QPainter::Antialiasing, false);
        pixmapItem1->setTransformationMode(Qt::FastTransformation); //use nearest neighbour and not smoothing
        view1->setStyleSheet("border: 2px solid red;");
        QObject::connect(scene1, &ClickableGraphicsScene::pixelClicked, this, &OrthogonalViews::onPixelClicked);
        }

    if (view2) {
        view2->setScene(scene2);
        scene2->addItem(pixmapItem2);
        view2->setRenderHint(QPainter::SmoothPixmapTransform, false);
        view2->setRenderHint(QPainter::Antialiasing, false);
        pixmapItem2->setTransformationMode(Qt::FastTransformation);
        view2->setStyleSheet("border: 2px solid green;");
        QObject::connect(scene2, &ClickableGraphicsScene::pixelClicked, this, &OrthogonalViews::onPixelClicked);
    }

    if (view3) {
        view3->setScene(scene3);
        scene3->addItem(pixmapItem3);
        view3->setRenderHint(QPainter::SmoothPixmapTransform, false);
        view3->setRenderHint(QPainter::Antialiasing, false);
        pixmapItem3->setTransformationMode(Qt::FastTransformation);
        view3->setStyleSheet("border: 2px solid blue;");
        QObject::connect(scene3, &ClickableGraphicsScene::pixelClicked, this, &OrthogonalViews::onPixelClicked);
    }
}


void OrthogonalViews::onPixelClicked(int id, int x, int y)
{
    emit pixelClicked(id, x, y);  // Emit the signal for main to handle
}

void OrthogonalViews::set3DArray(RealVector3D pixelData, const int nx, const int ny, const int nz) {
    int i,j,k;
    this->nx=nx; this->ny=ny; this->nz=nz;
    this->pixelData=pixelData;

    if (displayLimitSet==false) {
        //work out the initial min and max values
        displayMin = std::numeric_limits<double>::max();
        displayMax = std::numeric_limits<double>::min();

        for (i = 0; i < nx; ++i) {
            for (j = 0; j < ny; ++j) {
                for (k = 0; k < nz; ++k) {
                    displayMin = std::min(displayMin, pixelData[i][j][k]);
                    displayMax = std::max(displayMax, pixelData[i][j][k]);
                }
            }
        }
    }

    if (pixelsDimsSet==false) {
        //initally assume 1mm cubic voxels
        dx=1.0; dy=1.0; dz=1.0;
    }

    //create a scaled displayMin=black, displayMax=white 3D pixel array in 8bit 0-255
    create8bitArray();

}

int*** OrthogonalViews::create8bitArray() {
    //converts the double pixelData into 8bit 0-255 pixel values based on displayMax/Min
    int i,j,k;
    //delete array if already exists
    if (img8bit) {
        for (int i = 0; i < oldnx; ++i) {
            for (int j = 0; j < oldny; ++j) {
                delete[] img8bit[i][j]; // Delete inner 2D arrays
            }
            delete[] img8bit[i]; // Delete outer 1D array
        }
        delete[] img8bit; // Delete outermost 1D array
        img8bit = nullptr; // Set pointer to null to avoid dangling pointer
    }

    // Allocate memory for img8bit
    img8bit = new int**[nx];
    for (i = 0; i < nx; ++i) {
        img8bit[i] = new int*[ny];
        for (j = 0; j < ny; ++j) {
            img8bit[i][j] = new int[nz];
        }
    }

    //read the double data into the img8bit image pixel values
    for (i = 0; i < nx; ++i) {
        for (j = 0; j < ny; ++j) {
            for (k = 0; k < nz; ++k) {
                img8bit[i][j][k] = static_cast<int>(255*(pixelData[i][j][k] - displayMin) / (displayMax-displayMin));
                if (img8bit[i][j][k]<0) img8bit[i][j][k]=0;
                if (img8bit[i][j][k]>255) img8bit[i][j][k]=255;
            }
        }
    }

    //save these image dims as they may change when switching kspace to image with oversampling
    oldnx=this->nx; oldny=this->ny; oldnz=this->nz;

    return img8bit;
}

void OrthogonalViews::setDisplayLimits(double min, double max) {
    this->displayMax=max;
    this->displayMin=min;
    if (displayMin>displayMax) {
        displayMax=displayMin;
        qDebug() << "Warning min>max. Setting Max = Min = " << displayMin;
    }
    displayLimitSet=true;
    if (!pixelData.isEmpty()) {
        //recreate the display matrix based on new limits
        create8bitArray();
    }
}

void OrthogonalViews::addLines(bool show) {
    this->showLines=show;
    rowLineX->setVisible(show);
    colLineX->setVisible(show);
    rowLineY->setVisible(show);
    colLineY->setVisible(show);
    rowLineZ->setVisible(show);
    colLineZ->setVisible(show);
}

void OrthogonalViews::setPixelDims(double dx, double dy, double dz) {
    this->dx = dx;
    this->dy = dy;
    this->dz = dz;
    pixelsDimsSet=true;
}

void OrthogonalViews::showViews(int Xslice, int Yslice, int Zslice) {
    QPixmap pixmap;
    //this is where we extract the 3 planes from the img8bit array and put them into pixmaps

    //XPlane
    pixmap=generatePixmap(X,Xslice); //pixmap comes back at native scale
    pixmapItem1->setPixmap(pixmap);
    pixmapItem1->setTransform(QTransform::fromScale(dy, dz));

    if (showLines) setLines(X, &pixmap, Zslice, Yslice, colLineX, rowLineX);

    scene1->setSceneRect(pixmapItem1->sceneBoundingRect());
    view1->fitInView(scene1->sceneRect(), Qt::KeepAspectRatio);
    view1->show();

    //YPlane
    pixmap=generatePixmap(Y,Yslice);
    pixmapItem2->setPixmap(pixmap);
    pixmapItem2->setTransform(QTransform::fromScale(dx, dz));

    if (showLines) setLines(Y, &pixmap, Zslice, Xslice, colLineY, rowLineY);

    scene2->setSceneRect(pixmapItem2->sceneBoundingRect());
    view2->fitInView(scene2->sceneRect(), Qt::KeepAspectRatio);
    view2->show();

    //ZPlane
    pixmap=generatePixmap(Z,Zslice);
    pixmapItem3->setPixmap(pixmap);
    pixmapItem3->setTransform(QTransform::fromScale(dx, dy));

    if (showLines) setLines(Z, &pixmap, Yslice, Xslice, colLineZ, rowLineZ);

    scene3->setSceneRect(pixmapItem3->sceneBoundingRect());
    view3->fitInView(scene3->sceneRect(), Qt::KeepAspectRatio);
    view3->show();

}


QPixmap OrthogonalViews::generatePixmap(const Plane plane, const int slice) {
    QImage image;
    QPixmap pixmap;
    int w, h, d;

    switch (plane) {
    case X:
        w = ny;
        h = nz;
        d = nx;

        scene1->setWidthHeight(w,h);

        image = QImage(w, h, QImage::Format_Grayscale8);

        for (int j = 0; j < w; ++j) {
            for (int k = 0; k < h; ++k) {
                int value = img8bit[slice][j][k];
                image.setPixel(j, k, qRgb(value, value, value));
            }
        }
        break;
    case Y:
        w = nx;
        h = nz;
        d = ny;

        scene2->setWidthHeight(w,h);

        image = QImage(w, h, QImage::Format_Grayscale8);

        for (int j = 0; j < w; ++j) {
            for (int k = 0; k < h; ++k) {
                int value = img8bit[j][slice][k];
                image.setPixel(j, k, qRgb(value, value, value));
            }
        }
        break;
    case Z:
        w = nx;
        h = ny;
        d = nz;

        scene3->setWidthHeight(w,h);

        image = QImage(w, h, QImage::Format_Grayscale8);

        for (int j = 0; j < w; ++j) {
            for (int k = 0; k < h; ++k) {
                int value = img8bit[j][k][slice];
                image.setPixel(j, k, qRgb(value, value, value));
            }
        }
        break;
    default:
        throw std::invalid_argument("Invalid plane value");
    }

    if (slice >= d) {
        throw std::out_of_range("Invalid slice index");
    }

    pixmap = QPixmap::fromImage(image);

    //don't do any scaling here - return the native size image
    return pixmap;
}
void OrthogonalViews::setLines(Plane plane, QPixmap *pixmap, int row, int col, QGraphicsLineItem *rowLine, QGraphicsLineItem *colLine) {
    double imgWidth, imgHeight;
    QPen penRow, penCol;

    imgWidth=static_cast<double>(pixmap->width());
    imgHeight=static_cast<double>(pixmap->height());

    switch (plane) {
    case X: //y is left-right, z is up-down
        penRow.setColor(Qt::blue);
        penCol.setColor(Qt::green);
        break;
    case Y: //x is left-right, z is up-down
        penRow.setColor(Qt::blue);
        penCol.setColor(Qt::red);
        break;
    case Z: //x is left-right, y is up-down
        penRow.setColor(Qt::green);
        penCol.setColor(Qt::red);
        break;
    }

    penRow.setWidth(1);
    penCol.setWidth(1);
    penRow.setCosmetic(true); // Make the pen cosmetic
    penCol.setCosmetic(true); // Make the pen cosmetic

    // Because lines are child items of the pixmap item, coordinates are in native pixel space (0 to w, 0 to h)
    double lineYpos = 0.5 + row;
    double lineXpos = 0.5 + col;

    double bufferX = 0.5 + penRow.widthF();
    double bufferY = 0.5 + penCol.widthF();

    rowLine->setLine(bufferX, lineYpos, imgWidth - bufferX, lineYpos);
    colLine->setLine(lineXpos, bufferY, lineXpos, imgHeight - bufferY);


    //set line appearance
    rowLine->setPen(penRow);
    colLine->setPen(penCol);
}
