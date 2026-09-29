#ifndef PLUGINMANAGER_H
#define PLUGINMANAGER_H

#include <QString>
#include <QVector>
#include <memory>
#include "mwdata.h"

typedef QVector<QVector<QVector<QVector<double>>>> RealVector4D;

class ProcessManager;
class SharedMemoryManager;

/**
 * @class PluginManager
 * @brief Manages external Python plugin execution via separate processes
 * 
 * This class replaces the pybind11-based plugin system with a decoupled
 * process model. Plugins run as external Python scripts that modify
 * shared memory buffers.
 */
class PluginManager : public QObject
{
    Q_OBJECT
public:
    PluginManager(QObject* parent = nullptr);
    ~PluginManager();

    /**
     * @brief Execute a Python script as a plugin with shared memory access
     * @param pythonPath Path to the Python interpreter executable
     * @param scriptPath Path to the Python script to execute
     * @param dataMW Reference to MWdata that will be shared
     * @return true if execution succeeded, false otherwise
     */
    bool runPlugin(const QString& pythonPath, const QString& scriptPath, MWdata &dataMW);

    /**
     * @brief Get the accumulated output log from the last plugin execution
     * @return QString containing all messages, stdout, stderr from the plugin
     */
    QString getOutputLog() const { return outputLog; }

signals:
    /**
     * @brief Emitted whenever new log output is available
     * @param message The new log message to append
     */
    void logMessageAdded(const QString& message);

private:
    /**
     * @brief Extract bundled Python library to application data directory
     * @return Path to the extracted python directory, or empty string on failure
     */
    QString ensurePythonLibraryExtracted();
    
    void appendLog(const QString& message);
    
    std::unique_ptr<ProcessManager> processManager;
    std::unique_ptr<SharedMemoryManager> memoryManager;
    QString outputLog;
};

#endif // PLUGINMANAGER_H
