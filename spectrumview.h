#ifndef SPECTRUMVIEW_H
#define SPECTRUMVIEW_H

#include <QDialog>

#include <QtCharts/QChart>
#include <QtCharts/QChartView>
#include <QtCharts/QLineSeries>
#include <QMessageBox>
#include <QValueAxis>

namespace Ui {
class spectrumView;
}

class spectrumView : public QDialog
{
    Q_OBJECT

public:
    explicit spectrumView(QWidget *parent = nullptr);
    ~spectrumView();

    void showXYdata(QVector<double> xvals, QVector<double> yvals);
    void setTitle(QString title);
    void setLineColour(QColor colour);
    QValueAxis *xAxis, *yAxis;
signals:
    void windowClosed(); //custom signal to emit for mainwindow

protected:
    void closeEvent(QCloseEvent *event);

private:
    Ui::spectrumView *ui;
    QLineSeries *series;
};

#endif // SPECTRUMVIEW_H
