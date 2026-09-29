#include "OrthogonalViews.h"

OrthogonalViews::OrthogonalViews(QObject* parent) : QObject(parent) {
    //the X view
    scene1 = new ClickableGraphicsScene();
    pixmapItem1 = new QGraphicsPixmapItem();
    scene1->setID(1); //this id is required to identify where the mouse click is coming from
    rowLineX = new QGraphicsLineItem(); //the orthogonal lines drawn over the pixmap
    colLineX = new QGraphicsLineItem();

    //the Y view
    scene2 = new ClickableGraphicsScene();
    pixmapItem2 = new QGraphicsPixmapItem();
    scene2->setID(2); //this id is required to identify where the mouse click is coming from
    rowLineY = new QGraphicsLineItem(); //the orthogonal lines drawn over the pixmap
    colLineY = new QGraphicsLineItem();

    //the Z view
    scene3 = new ClickableGraphicsScene();
    pixmapItem3 = new QGraphicsPixmapItem();
    scene3->setID(3); //this id is required to identify where the mouse click is coming from
    rowLineZ = new QGraphicsLineItem(); //the orthogonal lines drawn over the pixmap
    colLineZ = new QGraphicsLineItem();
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
    if (view1) {
        view1->setScene(scene1);
        scene1->addItem(pixmapItem1); //add an pixmap holder for the slice
        scene1->addItem(rowLineX);
        scene1->addItem(colLineX);
        view1->setStyleSheet("border: 2px solid red;");
        QObject::connect(scene1, &ClickableGraphicsScene::pixelClicked, this, &OrthogonalViews::onPixelClicked);
        }

    if (view2) {
        view2->setScene(scene2);
        scene2->addItem(pixmapItem2);
        scene2->addItem(rowLineY);
        scene2->addItem(colLineY);
        view2->setStyleSheet("border: 2px solid green;");
        QObject::connect(scene2, &ClickableGraphicsScene::pixelClicked, this, &OrthogonalViews::onPixelClicked);
    }

    if (view3) {
        view3->setScene(scene3);
        scene3->addItem(pixmapItem3);
        scene3->addItem(rowLineZ);
        scene3->addItem(colLineZ);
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
    pixmap=generatePixmap(X,Xslice);
    pixmapItem1->setPixmap(pixmap);

    if (showLines) setLines(X,scene1, &pixmap, Zslice, Yslice, colLineX, rowLineX);

    scene1->setSceneRect(pixmapItem1->boundingRect());
    view1->fitInView(scene1->sceneRect(), Qt::KeepAspectRatio);
    view1->show();

    //YPlane
    pixmap=generatePixmap(Y,Yslice);
    pixmapItem2->setPixmap(pixmap);

    if (showLines) setLines(Y,scene2, &pixmap, Zslice, Xslice, colLineY, rowLineY);

    scene2->setSceneRect(pixmapItem2->boundingRect());
    view2->fitInView(scene2->sceneRect(), Qt::KeepAspectRatio);
    view2->show();

    //ZPlane
    pixmap=generatePixmap(Z,Zslice);
    pixmapItem3->setPixmap(pixmap);

    if (showLines) setLines(Z,scene3, &pixmap, Yslice, Xslice, colLineZ, rowLineZ);

    scene3->setSceneRect(pixmapItem3->boundingRect());
    view3->fitInView(scene3->sceneRect(), Qt::KeepAspectRatio);
    view3->show();

}


QPixmap OrthogonalViews::generatePixmap(const Plane plane, const int slice) {
    QImage image;
    QPixmap pixmap;
    QTransform transform; //used for scaling/stretching the image
    int w, h, d;
    double stretchWidth, stretchHeight;

    switch (plane) {
    case X:
        w = ny;
        h = nz;
        d = nx;
        stretchWidth=dy;
        stretchHeight=dz;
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
        stretchWidth=dx;
        stretchHeight=dz;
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
        stretchWidth=dx;
        stretchHeight=dy;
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
    //scale the image
    transform.scale(qreal(stretchWidth), qreal(stretchHeight));
    pixmap = pixmap.transformed(transform, Qt::FastTransformation);

    return pixmap;
}
void OrthogonalViews::setLines(Plane plane, ClickableGraphicsScene *scene, QPixmap *pixmap, int row, int col, QGraphicsLineItem *rowLine, QGraphicsLineItem *colLine) {
    double rowWidth, colWidth;
    double imgWidth, imgHeight;
    QPen penRow, penCol;
    QRectF sceneRect = scene->sceneRect();
    qreal sceneWidth = sceneRect.width();
    qreal sceneHeight = sceneRect.height();

    imgWidth=static_cast<double>(pixmap->width());
    imgHeight=static_cast<double>(pixmap->height());
    double buffer; // shorten the lines by this many pixels because otherwise they can extend beyond the pixmap

    switch (plane) {
    case X: //y is left-right, z is up-down
        colWidth=imgWidth/ny;
        rowWidth=imgHeight/nz;
        penRow.setColor(Qt::blue);
        penCol.setColor(Qt::green);
        break;
    case Y: //x is left-right, z is up-down
        colWidth=imgWidth/nx;
        rowWidth=imgHeight/nz;
        penRow.setColor(Qt::blue);
        penCol.setColor(Qt::red);
        break;
    case Z: //x is left-right, y is up-down
        colWidth=imgWidth/nx;
        rowWidth=imgHeight/ny;
        penRow.setColor(Qt::green);
        penCol.setColor(Qt::red);
        break;
    }

    penRow.setWidth(1);
    penCol.setWidth(1);
    penRow.setCosmetic(true); // Make the pen cosmetic
    penCol.setCosmetic(true); // Make the pen cosmetic

    double lineYpos=0.5*rowWidth+(rowWidth*row); //how far up the image to draw the horizontal line
    double lineXpos=0.5*colWidth+(colWidth*col); //haw far across the image to draw the verical line

    buffer=(colWidth/2)+penRow.widthF(); //shorten the lines by this many px at each end
    rowLine->setLine(buffer,lineYpos, sceneWidth-buffer, lineYpos);
    buffer=(rowWidth/2)+penCol.widthF(); //shorten the lines by this many px at each end
    colLine->setLine(lineXpos,buffer, lineXpos,sceneHeight-buffer);


    //set line appearance
    rowLine->setPen(penRow);
    colLine->setPen(penCol);
}
