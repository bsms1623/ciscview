#include "pluginmanager.h"
#include "processmanager.h"
#include "sharedmemorymanager.h"
#include <QDebug>
#include <QFileInfo>
#include <QFile>
#include <QJsonDocument>
#include <QJsonObject>
#include <QStandardPaths>
#include <QDir>
#include <QResource>
#include <QRegularExpression>
#include <QSettings>
#include <QDateTime>
#include <cstdint>
#include <cstring>

PluginManager::PluginManager(QObject* parent)
    : QObject(parent),
      processManager(std::make_unique<ProcessManager>()),
      memoryManager(std::make_unique<SharedMemoryManager>()) {
}

PluginManager::~PluginManager() {
}

void PluginManager::appendLog(const QString& message) {
    outputLog += message;
    emit logMessageAdded(message);  // Emit signal for real-time streaming
}

bool PluginManager::runPlugin(const QString& pythonPath, const QString& scriptPath, MWdata& dataMW) {
    outputLog.clear();
    appendLog("=== Plugin Execution Started ===\n");
    appendLog(QString("Python: %1\n").arg(pythonPath));
    appendLog(QString("Script: %1\n").arg(scriptPath));
    appendLog("\n");
    
    if (pythonPath.isEmpty() || scriptPath.isEmpty()) {
        appendLog("ERROR: Python path or script path is empty\n");
        qWarning() << "Python path or script path is empty";
        return false;
    }
    
    // Extract bundled Python library and get path to add to PYTHONPATH
    appendLog("Ensuring Python helper library is available...\n");
    QString pythonLibPath = ensurePythonLibraryExtracted();
    if (pythonLibPath.isEmpty()) {
        appendLog("ERROR: Failed to extract Python helper library\n");
        qWarning() << "Failed to extract Python helper library";
        return false;
    }
    appendLog(QString("Python library available at: %1\n\n").arg(pythonLibPath));

    // Probe the plugin for a declared required memory size (if supported)
    
    // Probe the plugin for a declared required memory size (if supported)
    appendLog("Probing plugin for required shared memory (if supported)...\n");
    bool probeSucceeded = false;
    quint64 probedRequiredSize = 0;
    if (processManager->executeScript(pythonPath, scriptPath, QString(), pythonLibPath, QStringList() << "--probe")) {
        QString probeOut = processManager->getStdOut();
        QString probeErr = processManager->getStdErr();
        QRegularExpression pre("REQUIRED_SHARED_MEMORY_BYTES:\\s*(\\d+)");
        QRegularExpressionMatch m = pre.match(probeOut + "\n" + probeErr);
        if (m.hasMatch()) {
            bool ok = false;
            quint64 val = m.captured(1).toULongLong(&ok);
            if (ok) { probedRequiredSize = val; probeSucceeded = true; appendLog(QString("Plugin probe requested %1 bytes\n").arg(val)); }
        }
    } else {
        appendLog("Plugin probe did not complete (continuing with default sizing)\n");
    }

    appendLog(QString("Python library available at: %1\n\n").arg(pythonLibPath));

    // Generate a unique memory handle based on the script plus pid/timestamp
    // to avoid collisions with stale segments from previous runs.
    QString baseName = QFileInfo(scriptPath).baseName();
    QString memoryHandle = QString("ciscview_shm_%1_%2_%3")
        .arg(baseName)
        .arg(qApp->applicationPid())
        .arg(QDateTime::currentMSecsSinceEpoch());
    appendLog(QString("Memory Handle: %1\n\n").arg(memoryHandle));
    
    // Read configured maximum plugin memory (GB) from settings.
    QSettings settings("CISC", "ciscview");
    double maxPluginGB = settings.value("MaxPluginMemory", 6.0).toDouble(); // default 6GB
    quint64 maxPluginBytes = static_cast<quint64>(maxPluginGB * (1ULL << 30));
    const int pluginTimeoutMs = settings.value("PluginTimeout", 300).toInt() * 1000; //default 5min - convert to ms

    // Calculate required shared memory size. Always start with the current
    // MWData-derived size (safe default). Only increase it if the plugin
    // probe requests a larger mapping; ignore smaller probe values.
    size_t defaultSize = SharedMemoryManager::getRequiredSize(dataMW);
    if (static_cast<quint64>(defaultSize) > maxPluginBytes) {
        appendLog(QString("Warning: current MWData required size (%1 bytes) exceeds configured MaxPluginMemory (%2 GiB). Proceeding but this may be unsafe.\n").arg(defaultSize).arg(maxPluginGB));
    }

    size_t requiredSize = defaultSize;
    if (probeSucceeded && probedRequiredSize > 0) {
        quint64 probed = static_cast<quint64>(probedRequiredSize);
        if (probed > static_cast<quint64>(requiredSize)) {
            // If the plugin requests more than the configured maximum, fail with helpful message
            if (probed > maxPluginBytes) {
                appendLog(QString("Plugin requested %1 bytes which exceeds configured MaxPluginMemory (%2 GiB). Increase the setting in Preferences -> Plugin Memory to allow this plugin.\n").arg(probed).arg(maxPluginGB));
                return false;
            }
            appendLog(QString("Plugin probe requests larger size (%1 bytes); using that\n").arg(probed));
            requiredSize = static_cast<size_t>(probed);
        } else {
            appendLog(QString("Plugin probe requested %1 bytes which is <= current size; ignoring probe and using current size (%2 bytes)\n").arg(probed).arg(requiredSize));
        }
    }
    appendLog(QString("Required shared memory size: %1 bytes\n").arg(requiredSize));
    qDebug() << "Required shared memory size:" << requiredSize << "bytes";
    
    // Create shared memory segment
    appendLog("Creating shared memory...\n");
    if (!memoryManager->createSharedMemory(memoryHandle, requiredSize)) {
        appendLog("ERROR: Failed to create shared memory segment\n");
        qWarning() << "Failed to create shared memory segment";
        return false;
    }
#ifdef _WIN32
    appendLog(QString("Created shared memory \"%1\" with size %2\n\n").arg(memoryHandle).arg(requiredSize));
#else
    appendLog(QString("Created shared memory \"%1\" with size %2 (SysV key %3)\n\n")
                  .arg(memoryHandle).arg(requiredSize).arg(memoryManager->getNativeSysVKey()));
#endif
    
    // Write MWdata to shared memory
    appendLog("Serializing and writing MWdata to shared memory...\n");
    // Compute checksum of current k-space so we can detect modifications by plugin
    auto computeKspaceHash = [&](const MWdata &m) -> uint64_t {
        uint64_t hash = 1469598103934665603ULL; // FNV-1a 64-bit offset basis
        const uint64_t prime = 1099511628211ULL;
        const auto &kv4 = m.kspaceReordered4D;
        for (int z = 0; z < kv4.size(); ++z) {
            const auto &planeZ = kv4[z];
            for (int y = 0; y < planeZ.size(); ++y) {
                const auto &rowY = planeZ[y];
                for (int x = 0; x < rowY.size(); ++x) {
                    const auto &vec = rowY[x];
                    for (int t = 0; t < vec.size(); ++t) {
                        const std::complex<double> &c = vec[t];
                        double re = c.real();
                        double im = c.imag();
                        uint64_t v;
                        std::memcpy(&v, &re, sizeof(double));
                        hash ^= v; hash *= prime;
                        std::memcpy(&v, &im, sizeof(double));
                        hash ^= v; hash *= prime;
                    }
                }
            }
        }
        return hash;
    };

    const uint64_t beforeHash = computeKspaceHash(dataMW);

    if (!memoryManager->writeMWdataToSharedMemory(dataMW)) {
        appendLog("ERROR: Failed to write data to shared memory\n");
        qWarning() << "Failed to write data to shared memory";
        return false;
    }
    appendLog("Data written successfully\n\n");
    
    // Write metadata file with shared memory details for Python to read
    QString metadataPath = QString("%1/.ciscview_plugin_%2.json")
        .arg(QStandardPaths::writableLocation(QStandardPaths::TempLocation))
        .arg(memoryHandle);
    
    appendLog("Writing metadata file...\n");
    // On Linux, we can use /proc to find the actual SysV key
    // On Windows, we write the predictable mapping name
    QJsonObject metadata;
    metadata["memory_handle"] = memoryHandle;
    metadata["size"] = static_cast<qint64>(requiredSize);
    metadata["layout"] = "XYZT";
    
#ifdef _WIN32
    // Windows: Write the predictable mapping name that Python can open
    metadata["mapping_name"] = memoryManager->getMappingName();
    metadata["platform"] = "windows";
#else
    // Linux: Write size for discovery via /proc/sysvipc/shm
    metadata["search_size"] = static_cast<qint64>(requiredSize);
    metadata["platform"] = "linux";
    const int sysvKey = memoryManager->getNativeSysVKey();
    if (sysvKey > 0) {
        metadata["sysv_key"] = sysvKey;
    }
#endif
    
    // Get the address of the shared memory (if attached)
    if (memoryManager->isAttached()) {
        // The shared memory should be attached after writeMWdataToSharedMemory
        metadata["attached"] = true;
    }
    
    QFile metadataFile(metadataPath);
    if (metadataFile.open(QIODevice::WriteOnly)) {
        metadataFile.write(QJsonDocument(metadata).toJson());
        metadataFile.close();
        appendLog(QString("Wrote metadata file: \"%1\"\n\n").arg(metadataPath));
        qDebug() << "Wrote metadata file:" << metadataPath;
        qDebug().noquote() << "Plugin metadata:" << QJsonDocument(metadata).toJson(QJsonDocument::Compact);
    } else {
        appendLog(QString("ERROR: Failed to write metadata file: %1\n").arg(metadataPath));
        qWarning() << "Failed to write metadata file:" << metadataPath;
    }
    
    // Execute the Python script with the memory handle
    appendLog(QString("Executing: \"%1\" %2 --mem_handle %3 (timeout %4 ms)\n").arg(pythonPath).arg(scriptPath).arg(memoryHandle).arg(pluginTimeoutMs));
    appendLog(QString("PYTHONPATH includes: %1\n\n").arg(pythonLibPath));
    bool executed = processManager->executeScript(pythonPath, scriptPath, memoryHandle, pythonLibPath, QStringList(), pluginTimeoutMs);
    QString stderr_output;
    QString stdout_output;
    if (!executed) {
        appendLog(QString("ERROR: Failed to execute Python script\n"));
        appendLog(QString("Process error: %1\n").arg(processManager->getLastError()));

        stderr_output = processManager->getStdErr();
        stdout_output = processManager->getStdOut();

        if (!stderr_output.isEmpty()) {
            appendLog("\n--- Python stderr ---\n");
            appendLog(stderr_output);
            appendLog("\n");
        }
        if (!stdout_output.isEmpty()) {
            appendLog("\n--- Python stdout ---\n");
            appendLog(stdout_output);
            appendLog("\n");
        }

        // Detect likely memory-related failures and suggest using the helper.
        QString combinedOut = stderr_output + "\n" + stdout_output;
        QRegularExpression memErrRe("(segmentation fault|segfault|bus error|mmap|memory error|valueerror: memory|buffer overflow|write beyond|out ?of ?memory|invalid memory reference)", QRegularExpression::CaseInsensitiveOption);
        if (memErrRe.match(combinedOut).hasMatch()) {
            appendLog("It looks like the plugin failed with a memory-related error.\n");
            appendLog("Suggestion: declare REQUIRED_SHARED_MEMORY_BYTES in your plugin to request a larger shared-memory region.\n");
            appendLog("Example:\n    from ciscview.plugin_api import max_kspace_size\n    REQUIRED_SHARED_MEMORY_BYTES = max_kspace_size(x=256, y=128, z=64, t=1)\n");
            appendLog("If your plugin can determine dimensions at import/probe time, compute and return the probe value so CiscView can preallocate.\n\n");
        } else {
            appendLog("No memory-specific token detected in plugin output.\n");
        }

        // No automatic resize+retry flow — fail fast. Plugins should provide
        // REQUIRED_SHARED_MEMORY_BYTES via probe mode to request a larger mapping.
        metadataFile.remove();
        return false;
    }
    
    // Capture Python output
    stdout_output = processManager->getStdOut();
    if (!stdout_output.isEmpty()) {
        appendLog("--- Python stdout ---\n");
        appendLog(stdout_output);
        appendLog("\n");
    }

    stderr_output = processManager->getStdErr();
    if (!stderr_output.isEmpty()) {
        appendLog("--- Python stderr ---\n");
        appendLog(stderr_output);
        appendLog("\n");
    }
    
    // Read modified data back from shared memory
    appendLog("Reading modified data from shared memory...\n");
    if (!memoryManager->readMWdataFromSharedMemory(dataMW)) {
        appendLog("ERROR: Failed to read data from shared memory\n");
        qWarning() << "Failed to read data from shared memory";
        metadataFile.remove();
        return false;
    }
    // Sanity-check: ensure k-space dimensions and header integers agree.
    try {
        const auto &kv4 = dataMW.kspaceReordered4D;
        if (!kv4.isEmpty() && !kv4[0].isEmpty() && !kv4[0][0].isEmpty() && !kv4[0][0][0].isEmpty()) {
            int szZ = kv4.size();
            int szY = kv4[0].size();
            int szX = kv4[0][0].size();
            int szT = kv4[0][0][0].size();
            appendLog(QString("K-space dims read: phase2=%1, phase1=%2, read=%3, time=%4\n").arg(szZ).arg(szY).arg(szX).arg(szT));
            appendLog(QString("Header before adjust: nrPnts=%1, nPhase1=%2, nPhase2=%3, tDim=%4\n").arg(dataMW.nrPnts).arg(dataMW.nPhase1).arg(dataMW.nPhase2).arg(dataMW.tDim));

            bool changed = false;
            if (dataMW.nrPnts != szX) { dataMW.nrPnts = szX; changed = true; }
            if (dataMW.nPhase1 != szY) { dataMW.nPhase1 = szY; changed = true; }
            if (dataMW.nPhase2 != szZ) { dataMW.nPhase2 = szZ; changed = true; }
            if (dataMW.tDim != szT) { dataMW.tDim = szT; changed = true; }

            if (changed) appendLog("Adjusted MWData header integers to match k-space dimensions.\n");
            // Use MWdata helper to resize internal 4D containers safely.
            try {
                int nx = dataMW.nrPnts;
                int ny = dataMW.nPhase1;
                int nz = dataMW.nPhase2;
                int nt = dataMW.tDim;
                dataMW.ensure4DContainersSized(nx, ny, nz, nt);
                // Recompute pixel dimensions so display aspect ratio remains correct
                if (dataMW.nrPnts > 0) dataMW.dRead = dataMW.fovRead * dataMW.overSamplingFactor / dataMW.nrPnts;
                if (dataMW.nPhase1 > 0) dataMW.dPhase1 = dataMW.fovPhase1 / dataMW.nPhase1;
                if (dataMW.nPhase2 > 0) dataMW.dPhase2 = dataMW.fovPhase2 / dataMW.nPhase2;
            } catch (...) {
                appendLog("Warning: failed to resize 4D containers after k-space change\n");
            }
        }
    } catch (...) {
        appendLog("Warning: exception while checking k-space dimensions\n");
    }
    appendLog("Data read successfully\n\n");

    // Compute checksum after plugin run and regenerate image space only if k-space changed
    const uint64_t afterHash = computeKspaceHash(dataMW);
    if (beforeHash != afterHash) {
        appendLog("Detected k-space modification by plugin; regenerating image space...\n");
        try {
            // k-space is stored in `kspaceReordered4D` by deserialization; regenerate
            // image space directly using the existing FFT pipeline.
            dataMW.regenerateImageSpace(true);
            appendLog("Image space regenerated\n\n");
        } catch (...) {
            appendLog("Warning: regenerateImageSpace threw an exception\n\n");
        }
    } else {
        appendLog("No k-space modification detected; skipping regeneration.\n\n");
    }
    
    // Clean up metadata file
    metadataFile.remove();
    
    appendLog("=== Plugin Execution Completed Successfully ===\n");
    qDebug() << "Plugin execution completed successfully";
    return true;
}

QString PluginManager::ensurePythonLibraryExtracted() {
    /**
     * Extract the bundled Python library from Qt resources to the application data directory.
     * This makes the 'ciscview' Python package importable by plugins.
     * 
     * On Windows: %LOCALAPPDATA%\ciscview\python\ciscview\
     * On Linux: ~/.local/share/ciscview/python/ciscview/
     * 
     * Returns the path to the python/ directory (parent of ciscview package).
     */
    
    QString appDataPath = QStandardPaths::writableLocation(QStandardPaths::AppDataLocation);
    QString pythonLibPath = appDataPath + "/python";
    QString packagePath = pythonLibPath + "/ciscview";
    
    // List of Python files to extract from resources
    QStringList pythonFiles = {
        ":/python/ciscview/__init__.py",
        ":/python/ciscview/plugin_api.py",
        ":/python/ciscview/shm.py",
        ":/python/ciscview/mwdata.py"
    };
    
    // Create directories if they don't exist
    QDir dir;
    if (!dir.mkpath(packagePath)) {
        qWarning() << "Failed to create directory:" << packagePath;
        return QString();
    }
    
    // Extract each file if it doesn't exist or is outdated
    for (const QString& resourcePath : pythonFiles) {
        // Get just the filename
        QString fileName = QFileInfo(resourcePath).fileName();
        QString targetPath = packagePath + "/" + fileName;
        
        // Check if file needs to be extracted/updated
        QFile targetFile(targetPath);
        QFile resourceFile(resourcePath);
        
        bool needsExtraction = false;
        
        if (!targetFile.exists()) {
            needsExtraction = true;
        } else {
            // Check if resource is newer (simple version check - compare sizes)
            if (resourceFile.open(QIODevice::ReadOnly)) {
                qint64 resourceSize = resourceFile.size();
                resourceFile.close();
                
                if (targetFile.open(QIODevice::ReadOnly)) {
                    qint64 targetSize = targetFile.size();
                    targetFile.close();
                    
                    if (resourceSize != targetSize) {
                        needsExtraction = true;
                    }
                }
            }
        }
        
        if (needsExtraction) {
            // Remove old file if exists
            if (targetFile.exists()) {
                targetFile.remove();
            }
            
            // Copy from resource to target
            if (resourceFile.open(QIODevice::ReadOnly)) {
                QByteArray data = resourceFile.readAll();
                resourceFile.close();
                
                if (targetFile.open(QIODevice::WriteOnly)) {
                    targetFile.write(data);
                    targetFile.close();
                    qDebug() << "Extracted Python library file:" << targetPath;
                } else {
                    qWarning() << "Failed to write file:" << targetPath;
                    return QString();
                }
            } else {
                qWarning() << "Failed to read resource:" << resourcePath;
                return QString();
            }
        }
    }
    
    qDebug() << "Python library ready at:" << pythonLibPath;
    return pythonLibPath;
}
