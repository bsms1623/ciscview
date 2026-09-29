#include "processmanager.h"
#include <QDebug>
#include <QStandardPaths>
#include <QProcessEnvironment>

ProcessManager::ProcessManager()
    : process(nullptr), lastExitCode(-1), lastExitStatus(QProcess::NormalExit) {
}

ProcessManager::~ProcessManager() {
    if (process && process->state() == QProcess::Running) {
        process->terminate();
        process->waitForFinished(3000);
    }
}

bool ProcessManager::executeScript(const QString& pythonPath, const QString& scriptPath,
                                   const QString& memoryHandle, const QString& pythonLibPath,
                                   const QStringList& extraArgs,
                                   int timeoutMs) {
    // Clear previous error state
    lastError.clear();
    lastStdOut.clear();
    lastStdErr.clear();
    lastExitCode = -1;
    lastExitStatus = QProcess::NormalExit;
    
    // Create a new process
    process = std::make_unique<QProcess>();
    
    // Set PYTHONPATH environment variable if library path provided
    if (!pythonLibPath.isEmpty()) {
        QProcessEnvironment env = QProcessEnvironment::systemEnvironment();
        QString existingPythonPath = env.value("PYTHONPATH");
        
        if (existingPythonPath.isEmpty()) {
            env.insert("PYTHONPATH", pythonLibPath);
        } else {
#ifdef Q_OS_WIN
            env.insert("PYTHONPATH", pythonLibPath + ";" + existingPythonPath);
#else
            env.insert("PYTHONPATH", pythonLibPath + ":" + existingPythonPath);
#endif
        }
        
        process->setProcessEnvironment(env);
        qDebug() << "Set PYTHONPATH to include:" << pythonLibPath;
    }
    
    // Build command and arguments
    QStringList arguments;
    arguments << scriptPath;
    // Add extra args first (e.g., --probe)
    if (!extraArgs.isEmpty()) arguments.append(extraArgs);
    // Only add memory handle if provided (probe may omit it)
    if (!memoryHandle.isEmpty()) {
        arguments << "--mem_handle" << memoryHandle;
    }

    qDebug() << "Executing:" << pythonPath << arguments;
    
    // Start the process
    process->start(pythonPath, arguments);
    
    // Wait for process to finish
    bool finished = process->waitForFinished(timeoutMs);
    
    // Capture output
    lastStdOut = QString::fromUtf8(process->readAllStandardOutput());
    lastStdErr = QString::fromUtf8(process->readAllStandardError());
    lastExitCode = process->exitCode();
    lastExitStatus = process->exitStatus();
    
    if (!finished) {
        lastError = "Process timed out after " + QString::number(timeoutMs) + "ms";
        qWarning() << lastError;
        process->terminate();
        process->waitForFinished(1000);
        return false;
    }
    
    if (lastExitStatus != QProcess::NormalExit) {
        lastError = "Process crashed or was killed. Exit code: " + QString::number(lastExitCode);
        qWarning() << lastError;
        if (!lastStdErr.isEmpty()) {
            qWarning() << "stderr:" << lastStdErr;
        }
        return false;
    }
    
    if (lastExitCode != 0) {
        lastError = "Process exited with code " + QString::number(lastExitCode);
        qWarning() << lastError;
        if (!lastStdErr.isEmpty()) {
            qWarning() << "stderr:" << lastStdErr;
        }
        return false;
    }
    
    qDebug() << "Process completed successfully";
    if (!lastStdOut.isEmpty()) {
        qDebug() << "stdout:" << lastStdOut;
    }
    
    return true;
}

bool ProcessManager::isLastExitNormal() const {
    return lastExitStatus == QProcess::NormalExit;
}

int ProcessManager::getLastExitCode() const {
    return lastExitCode;
}

QString ProcessManager::readProcessOutput(QProcess* proc) {
    if (!proc) {
        return QString();
    }
    return QString::fromUtf8(proc->readAllStandardOutput());
}
