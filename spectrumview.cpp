#include "spectrumview.h"
#include "ui_spectrumview.h"

spectrumView::spectrumView(QWidget *parent)
    : QDialog(parent)
    , ui(new Ui::spectrumView)
{
    ui->setupUi(this);

    QChart *chart = new QChart();

    ui->spectrum->setChart(chart);
    // Create a series object once and add it to the chart
    series = new QLineSeries();
    chart->addSeries(series);

    //attach axes - these are more configurable than the default axes
    xAxis = new QValueAxis();
    yAxis = new QValueAxis();
    chart->addAxis(xAxis, Qt::AlignBottom);
    chart->addAxis(yAxis, Qt::AlignLeft);
    series->attachAxis(xAxis);
    series->attachAxis(yAxis);
}

spectrumView::~spectrumView()
{
    delete ui;
}

void spectrumView::showXYdata(QVector<double> xvals, QVector<double> yvals)
{
    if (xvals.size() != yvals.size()) {
        QMessageBox::critical(nullptr,"Problem with input data!","Different number of x and y values!");
        return;
    }

    // Clear the old data
    series->clear();

    // Append new data
    for (int i = 0; i < xvals.size(); ++i) series->append(xvals[i], yvals[i]);

    // Refresh the axes
    ui->spectrum->chart()->legend()->hide();
    xAxis->setRange(*std::min_element(xvals.begin(), xvals.end()), *std::max_element(xvals.begin(), xvals.end()));
    yAxis->setRange(*std::min_element(yvals.begin(), yvals.end()), *std::max_element(yvals.begin(), yvals.end()));
    ui->spectrum->chart()->update();

}

void spectrumView::setTitle(QString title)
{
    setWindowTitle(title); //to save space add title to windowTitle rather than chart
}

void spectrumView::setLineColour(QColor colour) {
    QPen pen(colour);
    series->setPen(pen);
}

//we need to over-ride the default closeEvent so that it emits a signal that mainwindow can pick up
void spectrumView::closeEvent(QCloseEvent *event)
{
    emit windowClosed(); //this is what is emitted and is picked up by the mainwindow connect() function
    QDialog::closeEvent(event);
}




