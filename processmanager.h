#ifndef PROCESSMANAGER_H
#define PROCESSMANAGER_H

#include <QString>
#include <QProcess>
#include <memory>
#include <functional>

/**
 * @class ProcessManager
 * @brief Manages external Python process execution
 * 
 * Handles launching Python scripts as separate processes with proper
 * argument passing for shared memory communication.
 */
class ProcessManager {
public:
    ProcessManager();
    ~ProcessManager();

    /**
     * @brief Execute a Python script as a subprocess
     * 
     * @param pythonPath Path to the Python interpreter executable
     * @param scriptPath Path to the Python script file
     * @param memoryHandle Identifier for the shared memory segment
     * @param pythonLibPath Path to add to PYTHONPATH (optional, for helper libraries)
     * @param timeoutMs Timeout in milliseconds (0 = no timeout, default 120000 = 2 minutes)
     * @return true if execution completed successfully, false otherwise
     */
    bool executeScript(const QString& pythonPath, const QString& scriptPath,
                       const QString& memoryHandle, const QString& pythonLibPath = QString(),
                       const QStringList& extraArgs = QStringList(),
                       int timeoutMs = 120000);

    /**
     * @brief Get error message from last execution
     */
    QString getLastError() const { return lastError; }

    /**
     * @brief Get standard output from last execution
     */
    QString getStdOut() const { return lastStdOut; }

    /**
     * @brief Get standard error from last execution
     */
    QString getStdErr() const { return lastStdErr; }

    /**
     * @brief Check if the last process exited normally
     */
    bool isLastExitNormal() const;

    /**
     * @brief Get the exit code from the last process
     */
    int getLastExitCode() const;

private:
    std::unique_ptr<QProcess> process;
    QString lastError;
    QString lastStdOut;
    QString lastStdErr;
    int lastExitCode;
    QProcess::ExitStatus lastExitStatus;

    /**
     * @brief Helper to read all available output from a process
     */
    QString readProcessOutput(QProcess* proc);
};

#endif // PROCESSMANAGER_H
