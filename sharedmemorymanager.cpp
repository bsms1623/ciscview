#include "sharedmemorymanager.h"
#include <QDataStream>
#include <QByteArray>
#include <QDebug>
#include <cstring>
#ifndef _WIN32
#include <sys/ipc.h>
#include <sys/shm.h>
#include <QFile>
#endif

SharedMemoryManager::SharedMemoryManager()
#ifdef _WIN32
    : hMapFile(NULL), pBuffer(nullptr), hMutex(NULL), mappingNameWin(), bufferSize(0)
#else
    : sharedMemory(nullptr), semaphore(nullptr), bufferSize(0)
#endif
{
}

SharedMemoryManager::~SharedMemoryManager() {
    detach();
}

QString SharedMemoryManager::getMappingName() const {
#ifdef _WIN32
    if (!mappingNameWin.isEmpty()) {
        return mappingNameWin;
    }
    return QString("Global\\CiscView_%1").arg(currentHandle);
#else
    return currentHandle;  // On Linux, just return the handle
#endif
}

bool SharedMemoryManager::createSharedMemory(const QString& memoryHandle, size_t size) {
    currentHandle = memoryHandle;
    bufferSize = size;
#ifdef _WIN32
    // Windows: Use native Win32 CreateFileMappingW with Global->Local fallback
    const QString globalName = QString("Global\\CiscView_%1").arg(currentHandle);
    const QString localName = QString("Local\\CiscView_%1").arg(currentHandle);

    auto tryCreate = [&](const QString& name) -> bool {
        std::wstring wName = name.toStdWString();

        // Create a named mutex for synchronization
        std::wstring mutexName = (name + "_mutex").toStdWString();
        hMutex = CreateMutexW(NULL, FALSE, mutexName.c_str());
        if (!hMutex) {
            qWarning() << "Failed to create mutex:" << GetLastError();
            return false;
        }

        // Create the file mapping
        hMapFile = CreateFileMappingW(
            INVALID_HANDLE_VALUE,    // Use system paging file
            NULL,                    // Default security
            PAGE_READWRITE,          // Read/write access
            0,                       // High-order DWORD of size
            static_cast<DWORD>(size),// Low-order DWORD of size
            wName.c_str()            // Name of mapping object
        );

        if (!hMapFile) {
            qWarning() << "Failed to create file mapping:" << GetLastError();
            CloseHandle(hMutex);
            hMutex = NULL;
            return false;
        }

        // Map view of the file
        pBuffer = MapViewOfFile(
            hMapFile,
            FILE_MAP_ALL_ACCESS,
            0,
            0,
            size
        );

        if (!pBuffer) {
            qWarning() << "Failed to map view of file:" << GetLastError();
            CloseHandle(hMapFile);
            CloseHandle(hMutex);
            hMapFile = NULL;
            hMutex = NULL;
            return false;
        }

        mappingNameWin = name;
        return true;
    };

    if (!tryCreate(globalName)) {
        qWarning() << "Global mapping failed, trying Local mapping...";
        if (!tryCreate(localName)) {
            return false;
        }
    }

    qDebug() << "Created Win32 shared memory:" << mappingNameWin << "size:" << size;
    return true;
    
#else
    // Linux: Keep existing QSharedMemory implementation
    sharedMemory = std::make_unique<QSharedMemory>(memoryHandle);
    semaphore = std::make_unique<QSystemSemaphore>(memoryHandle + "_sem", 1);
    
    // Remove any existing segment first
    if (sharedMemory->isAttached()) {
        sharedMemory->detach();
    }
    // Force removal of stale segment
    sharedMemory->setKey(memoryHandle);
    sharedMemory->detach();
    sharedMemory->setKey(QString());  // Clear key
    
    // Create fresh QSharedMemory instance
    sharedMemory = std::make_unique<QSharedMemory>(memoryHandle);
    
    // Create new segment
    if (!sharedMemory->create(size)) {
        qWarning() << "Failed to create shared memory:" << sharedMemory->errorString();
        
        // If it already exists, try to attach first then detach
        if (sharedMemory->attach()) {
            qDebug() << "Attached to existing segment, detaching...";
            sharedMemory->detach();
        }
        
        // Try again
        sharedMemory = std::make_unique<QSharedMemory>(memoryHandle);
        if (!sharedMemory->create(size)) {
            qWarning() << "Still failed to create shared memory:" << sharedMemory->errorString();
            return false;
        }
    }
    
    qDebug() << "Created shared memory" << memoryHandle << "with size" << size;
    return true;
#endif
}

bool SharedMemoryManager::attachSharedMemory(const QString& memoryHandle) {
    currentHandle = memoryHandle;
    
#ifdef _WIN32
    // Windows: Open existing file mapping with Global->Local fallback
    const QString globalName = QString("Global\\CiscView_%1").arg(currentHandle);
    const QString localName = QString("Local\\CiscView_%1").arg(currentHandle);

    auto tryAttach = [&](const QString& name) -> bool {
        std::wstring wName = name.toStdWString();

        // Open the named mutex
        std::wstring mutexName = (name + "_mutex").toStdWString();
        hMutex = OpenMutexW(SYNCHRONIZE, FALSE, mutexName.c_str());
        if (!hMutex) {
            qWarning() << "Failed to open mutex:" << GetLastError();
            return false;
        }

        // Open the file mapping
        hMapFile = OpenFileMappingW(
            FILE_MAP_ALL_ACCESS,
            FALSE,
            wName.c_str()
        );

        if (!hMapFile) {
            qWarning() << "Failed to open file mapping:" << GetLastError();
            CloseHandle(hMutex);
            hMutex = NULL;
            return false;
        }

        // Map view of the file
        pBuffer = MapViewOfFile(
            hMapFile,
            FILE_MAP_ALL_ACCESS,
            0,
            0,
            0  // Map entire file
        );

        if (!pBuffer) {
            qWarning() << "Failed to map view of file:" << GetLastError();
            CloseHandle(hMapFile);
            CloseHandle(hMutex);
            hMapFile = NULL;
            hMutex = NULL;
            return false;
        }

        mappingNameWin = name;
        return true;
    };

    if (!tryAttach(globalName)) {
        qWarning() << "Global mapping attach failed, trying Local mapping...";
        if (!tryAttach(localName)) {
            return false;
        }
    }

    qDebug() << "Attached to Win32 shared memory:" << mappingNameWin;
    return true;
    
#else
    // Linux: Keep existing QSharedMemory implementation
    sharedMemory = std::make_unique<QSharedMemory>(memoryHandle);
    semaphore = std::make_unique<QSystemSemaphore>(memoryHandle + "_sem", 1);
    
    if (!sharedMemory->attach()) {
        qWarning() << "Failed to attach to shared memory:" << sharedMemory->errorString();
        return false;
    }
    
    qDebug() << "Attached to shared memory" << memoryHandle;
    return true;
#endif
}

void SharedMemoryManager::detach() {
#ifdef _WIN32
    if (pBuffer) {
        UnmapViewOfFile(pBuffer);
        pBuffer = nullptr;
    }
    if (hMapFile) {
        CloseHandle(hMapFile);
        hMapFile = NULL;
    }
    if (hMutex) {
        CloseHandle(hMutex);
        hMutex = NULL;
    }
    mappingNameWin.clear();
#else
    if (sharedMemory && sharedMemory->isAttached()) {
        sharedMemory->detach();
    }
    sharedMemory = nullptr;
    semaphore = nullptr;
#endif
}

bool SharedMemoryManager::lockSemaphore() {
#ifdef _WIN32
    if (!hMutex) {
        qWarning() << "Mutex not initialized";
        return false;
    }
    DWORD result = WaitForSingleObject(hMutex, INFINITE);
    return (result == WAIT_OBJECT_0);
#else
    if (!semaphore) {
        qWarning() << "Semaphore not initialized";
        return false;
    }
    semaphore->acquire();
    return true;
#endif
}

bool SharedMemoryManager::unlockSemaphore() {
#ifdef _WIN32
    if (!hMutex) {
        qWarning() << "Mutex not initialized";
        return false;
    }
    return ReleaseMutex(hMutex) != 0;
#else
    if (!semaphore) {
        qWarning() << "Semaphore not initialized";
        return false;
    }
    semaphore->release();
    return true;
#endif
}

bool SharedMemoryManager::isAttached() const {
#ifdef _WIN32
    return (pBuffer != nullptr);
#else
    return sharedMemory && sharedMemory->isAttached();
#endif
}

QByteArray SharedMemoryManager::serialize4DArray(const RealVector4D& data,
                                                   uint32_t& dimT, uint32_t& dimZ,
                                                   uint32_t& dimY, uint32_t& dimX) {
    // Internal real layout is [X][Y][Z][T].
    const uint32_t sizeX = data.size();
    if (sizeX == 0) {
        return QByteArray();
    }
    
    const uint32_t sizeY = data[0].size();
    if (sizeY == 0) {
        return QByteArray();
    }
    
    const uint32_t sizeZ = data[0][0].size();
    if (sizeZ == 0) {
        return QByteArray();
    }
    
    const uint32_t sizeT = data[0][0][0].size();

    // Keep function output compatible with caller contract:
    // caller writes (dimX, dimY, dimZ, dimT) to stream as wire [X,Y,Z,T].
    dimT = sizeT;
    dimZ = sizeZ;
    dimY = sizeY;
    dimX = sizeX;
    
    size_t totalElements = (size_t)sizeX * sizeY * sizeZ * sizeT;
    QByteArray buffer;
    buffer.resize(totalElements * sizeof(double));
    
    double* ptr = reinterpret_cast<double*>(buffer.data());
    size_t index = 0;
    
    // Write buffer in wire traversal order [X][Y][Z][T].
    for (uint32_t x = 0; x < sizeX; ++x) {
        for (uint32_t y = 0; y < sizeY; ++y) {
            for (uint32_t z = 0; z < sizeZ; ++z) {
                for (uint32_t t = 0; t < sizeT; ++t) {
                    ptr[index++] = data[x][y][z][t];
                }
            }
        }
    }
    
    return buffer;
}

RealVector4D SharedMemoryManager::deserialize4DArray(const double* data,
                                                      uint32_t dimT, uint32_t dimZ,
                                                      uint32_t dimY, uint32_t dimX) {
    // Inputs are passed in as (T, Z, Y, X).
    // Internal real layout is [X][Y][Z][T].
    const uint32_t sizeT = dimT;
    const uint32_t sizeZ = dimZ;
    const uint32_t sizeY = dimY;
    const uint32_t sizeX = dimX;

    RealVector4D result(sizeX, QVector<QVector<QVector<double>>>(
        sizeY, QVector<QVector<double>>(sizeZ, QVector<double>(sizeT))));
    
    const double* ptr = data;
    size_t index = 0;
    
    // Buffer traversal order is wire [X][Y][Z][T].
    for (uint32_t x = 0; x < sizeX; ++x) {
        for (uint32_t y = 0; y < sizeY; ++y) {
            for (uint32_t z = 0; z < sizeZ; ++z) {
                for (uint32_t t = 0; t < sizeT; ++t) {
                    result[x][y][z][t] = ptr[index++];
                }
            }
        }
    }
    
    return result;
}

QByteArray SharedMemoryManager::serializeComplex4DArray(const ComplexVector4D& data,
                                                         uint32_t& dimT, uint32_t& dimZ,
                                                         uint32_t& dimY, uint32_t& dimX) {
    // Internal complex layout is [Z][Y][X][T].
    // Wire format will be written as [X][Y][Z][T] by caller using these returned values.
    const uint32_t sizeZ = data.size();
    if (sizeZ == 0) {
        return QByteArray();
    }
    
    const uint32_t sizeY = data[0].size();
    if (sizeY == 0) {
        return QByteArray();
    }
    
    const uint32_t sizeX = data[0][0].size();
    if (sizeX == 0) {
        return QByteArray();
    }
    
    const uint32_t sizeT = data[0][0][0].size();

    // Return actual dimensions in internal order [T][Z][Y][X]
    // Caller will write then as [X][Y][Z][T]
    dimT = sizeT;
    dimZ = sizeZ;
    dimY = sizeY;
    dimX = sizeX;
    
    size_t totalElements = (size_t)sizeX * sizeY * sizeZ * sizeT;
    QByteArray buffer;
    buffer.resize(totalElements * sizeof(std::complex<double>));
    
    std::complex<double>* ptr = reinterpret_cast<std::complex<double>*>(buffer.data());
    size_t index = 0;
    
    for (uint32_t x = 0; x < sizeX; ++x) {
        for (uint32_t y = 0; y < sizeY; ++y) {
            for (uint32_t z = 0; z < sizeZ; ++z) {
                for (uint32_t t = 0; t < sizeT; ++t) {
                    ptr[index++] = data[z][y][x][t];
                }
            }
        }
    }
    
    return buffer;
}

ComplexVector4D SharedMemoryManager::deserializeComplex4DArray(const void* data,
                                                               uint32_t dimT, uint32_t dimZ,
                                                               uint32_t dimY, uint32_t dimX) {
    // Reconstruct internal complex layout [Z][Y][X][T] from received dimensions.
    ComplexVector4D result(dimZ, QVector<QVector<QVector<std::complex<double>>>>(
        dimY, QVector<QVector<std::complex<double>>>(dimX, QVector<std::complex<double>>(dimT))));
    
    const std::complex<double>* ptr = static_cast<const std::complex<double>*>(data);
    size_t index = 0;
    
    for (uint32_t x = 0; x < dimX; ++x) {
        for (uint32_t y = 0; y < dimY; ++y) {
            for (uint32_t z = 0; z < dimZ; ++z) {
                for (uint32_t t = 0; t < dimT; ++t) {
                    result[z][y][x][t] = ptr[index++];
                }
            }
        }
    }
    
    return result;
}

QByteArray SharedMemoryManager::serializeMWdata(const MWdata& data) {
    QByteArray buffer;
    QDataStream stream(&buffer, QIODevice::WriteOnly);
    stream.setByteOrder(QDataStream::LittleEndian);
    
    // Write magic number and version
    stream << (quint32)0xDEADBEEF;
    stream << (quint32)1;  // version
    
    // Reserve space for data size (we'll update it later)
    qint64 dataSizePos = stream.device()->pos();
    stream << (quint32)0;  // placeholder
    
    // Serialize scalar doubles
    stream << data.amplitude90 << data.amplitude180 << data.acqTime
           << data.b1Freq << data.bandwidth << data.dwellTime
           << data.echoTime << data.fovPhase1 << data.fovPhase2
           << data.fovRead << data.hfFactor << data.pulseLength
           << data.rampTime << data.repTime << data.rxGain << data.rxPhase
           << data.imageMinValue << data.imageMaxValue
           << data.dRead << data.dPhase1 << data.dPhase2;
    
    // Serialize integers
    stream << (qint32)data.etLength << (qint32)data.expNr
        << (qint32)data.nDummies << (qint32)data.nPhase1
        << (qint32)data.nPhase2 << (qint32)data.nrPnts
        << (qint32)data.nrPntsRecon << (qint32)data.nrScans
        << (qint32)data.tDim << (qint32)data.overSamplingFactor;
    // Expose wrap/shift state so plugins can see how many PE lines were wrapped
    stream << (qint32)data.dim0shift << (qint32)data.dim1shift << (qint32)data.dim2shift;

    // Serialize QString fields
    stream << data.accumulate << data.autoPhase << data.circWindow
        << data.dataDirectory << data.experiment << data.expName
        << data.filter << data.filterType << data.flatFilter
        << data.halfFourier << data.incExpNr << data.kTraject
        << data.overSampling << data.plane << data.read180Amp
        << data.saveData << data.timeMag << data.usePhaseCycle
        << data.windowSize;
    
    // Serialize 4D magnitude image array.
    // For oversampled datasets with trimming enabled, magnitudeImage4D can still
    // be allocated at full nrPnts width while only the first nrPntsRecon columns
    // are active. Send only active columns to keep plugin geometry consistent.
    RealVector4D imageForWire = data.magnitudeImage4D;
    if (data.overSampling == "yes"
        && data.nrPntsRecon > 0
        && !imageForWire.isEmpty()
        && data.nrPntsRecon < imageForWire.size()) {
        imageForWire.resize(data.nrPntsRecon);
    }

    uint32_t dimT, dimZ, dimY, dimX;
    QByteArray imageData = serialize4DArray(imageForWire, dimT, dimZ, dimY, dimX);
    stream << dimX << dimY << dimZ << dimT;
    stream << imageData;
    
    // Serialize 4D k-space array (complex data)
    QByteArray kspaceData = serializeComplex4DArray(data.kspaceReordered4D, dimT, dimZ, dimY, dimX);
    stream << dimX << dimY << dimZ << dimT;
    stream << kspaceData;
    
    // Update data size
    qint64 endPos = stream.device()->pos();
    qint32 dataSize = endPos - dataSizePos - 4;
    stream.device()->seek(dataSizePos);
    stream << (quint32)dataSize;
    
    return buffer;
}

bool SharedMemoryManager::deserializeMWdata(const QByteArray& buffer, MWdata& data) {
    QDataStream stream(buffer);
    stream.setByteOrder(QDataStream::LittleEndian);
    
    // Verify magic number
    quint32 magic;
    stream >> magic;
    if (magic != 0xDEADBEEF) {
        qWarning() << "Invalid magic number in shared memory";
        return false;
    }
    
    quint32 version;
    stream >> version;
    if (version != 1) {
        qWarning() << "Unsupported shared memory version:" << version;
        return false;
    }
    
    quint32 dataSize;
    stream >> dataSize;
    
    // Deserialize scalar doubles
    stream >> data.amplitude90 >> data.amplitude180 >> data.acqTime
           >> data.b1Freq >> data.bandwidth >> data.dwellTime
           >> data.echoTime >> data.fovPhase1 >> data.fovPhase2
           >> data.fovRead >> data.hfFactor >> data.pulseLength
           >> data.rampTime >> data.repTime >> data.rxGain >> data.rxPhase
           >> data.imageMinValue >> data.imageMaxValue
           >> data.dRead >> data.dPhase1 >> data.dPhase2;
    
    // Deserialize integers
    qint32 intVal;
    stream >> intVal; data.etLength = intVal;
    stream >> intVal; data.expNr = intVal;
    stream >> intVal; data.nDummies = intVal;
    stream >> intVal; data.nPhase1 = intVal;
    stream >> intVal; data.nPhase2 = intVal;
    stream >> intVal; data.nrPnts = intVal;
    stream >> intVal; data.nrPntsRecon = intVal;
    stream >> intVal; data.nrScans = intVal;
    stream >> intVal; data.tDim = intVal;
    stream >> intVal; data.overSamplingFactor = intVal;
    // Read wrap/shift state (added to serialization format)
    stream >> intVal; data.dim0shift = intVal;
    stream >> intVal; data.dim1shift = intVal;
    stream >> intVal; data.dim2shift = intVal;

    // Deserialize QString fields
    stream >> data.accumulate >> data.autoPhase >> data.circWindow
        >> data.dataDirectory >> data.experiment >> data.expName
        >> data.filter >> data.filterType >> data.flatFilter
        >> data.halfFourier >> data.incExpNr >> data.kTraject
        >> data.overSampling >> data.plane >> data.read180Amp
        >> data.saveData >> data.timeMag >> data.usePhaseCycle
        >> data.windowSize;
    
    // Deserialize 4D magnitude image array
    quint32 dimX, dimY, dimZ, dimT;
    stream >> dimX >> dimY >> dimZ >> dimT;
    
    QByteArray imageData;
    stream >> imageData;
    
    if (imageData.size() != (int)(dimT * dimZ * dimY * dimX * sizeof(double))) {
        qWarning() << "Image data size mismatch in deserialization";
        return false;
    }
    
    data.magnitudeImage4D = deserialize4DArray(
    reinterpret_cast<const double*>(imageData.data()),
    dimT, dimZ, dimY, dimX);

    // Synchronize display/image-space dimensions with plugin-returned image shape.
    // Keep raw readout width (nrPnts) to be finalized from k-space dimensions below.
    data.nrPntsRecon = static_cast<int>(dimX);
    data.nPhase1 = static_cast<int>(dimY);
    data.nPhase2 = static_cast<int>(dimZ);
    data.tDim = static_cast<int>(dimT);
    
    // Deserialize 4D k-space array (complex data)
    quint32 kspaceDimX, kspaceDimY, kspaceDimZ, kspaceDimT;
    stream >> kspaceDimX >> kspaceDimY >> kspaceDimZ >> kspaceDimT;
    
    QByteArray kspaceData;
    stream >> kspaceData;
    
    if (kspaceData.size() != (int)(kspaceDimT * kspaceDimZ * kspaceDimY * kspaceDimX * sizeof(std::complex<double>))) {
        qWarning() << "K-space data size mismatch in deserialization";
        return false;
    }
    
    data.kspaceReordered4D = deserializeComplex4DArray(
        kspaceData.data(),
        kspaceDimT, kspaceDimZ, kspaceDimY, kspaceDimX);

    // Preserve oversampling semantics:
    // - nrPntsRecon tracks image-space X dimension
    // - nrPnts tracks raw readout width from k-space when present
    data.nrPnts = (kspaceDimX > 0) ? static_cast<int>(kspaceDimX)
                                   : static_cast<int>(dimX);
    
    return true;
}

bool SharedMemoryManager::writeMWdataToSharedMemory(const MWdata& data) {
    if (!isAttached()) {
        qWarning() << "Shared memory not attached";
        return false;
    }
    
    if (!lockSemaphore()) {
        qWarning() << "Failed to acquire semaphore lock";
        return false;
    }
    
    QByteArray serialized = serializeMWdata(data);
    
#ifdef _WIN32
    if (serialized.size() > (int)bufferSize) {
        qWarning() << "Serialized data too large for shared memory segment"
                   << "serialized=" << serialized.size()
                   << "allocated=" << bufferSize;
        unlockSemaphore();
        return false;
    }
    
    std::memcpy(pBuffer, serialized.data(), serialized.size());
#else
    if (serialized.size() > sharedMemory->size()) {
        qWarning() << "Serialized data too large for shared memory segment"
                   << "serialized=" << serialized.size()
                   << "allocated=" << sharedMemory->size();
        unlockSemaphore();
        return false;
    }
    
    char* ptr = static_cast<char*>(sharedMemory->data());
    std::memcpy(ptr, serialized.data(), serialized.size());
#endif
    
    if (!unlockSemaphore()) {
        qWarning() << "Failed to release semaphore lock";
        return false;
    }
    
    return true;
}

bool SharedMemoryManager::readMWdataFromSharedMemory(MWdata& data) {
    if (!isAttached()) {
        qWarning() << "Shared memory not attached";
        return false;
    }
    
    if (!lockSemaphore()) {
        qWarning() << "Failed to acquire semaphore lock";
        return false;
    }
    
#ifdef _WIN32
    QByteArray buffer(static_cast<const char*>(pBuffer), bufferSize);
#else
    char* ptr = static_cast<char*>(sharedMemory->data());
    QByteArray buffer(ptr, sharedMemory->size());
#endif
    
    bool success = deserializeMWdata(buffer, data);
    
    if (!unlockSemaphore()) {
        qWarning() << "Failed to release semaphore lock";
        return false;
    }
    
    return success;
}

size_t SharedMemoryManager::getRequiredSize(const MWdata& data) {
    // Estimate total serialized payload size for QDataStream format.

    size_t stringSize = 0;
    // Each QString stores a 4-byte length + UTF-16 payload (2 bytes per QChar).
    auto qstrCost = [](const QString& s) -> size_t {
        return sizeof(quint32) + (size_t)s.size() * 2;
    };

    stringSize += qstrCost(data.accumulate) + qstrCost(data.autoPhase) + qstrCost(data.circWindow);
    stringSize += qstrCost(data.dataDirectory) + qstrCost(data.experiment) + qstrCost(data.expName);
    stringSize += qstrCost(data.filter) + qstrCost(data.filterType) + qstrCost(data.flatFilter);
    stringSize += qstrCost(data.halfFourier) + qstrCost(data.incExpNr) + qstrCost(data.kTraject) + qstrCost(data.overSampling);
    stringSize += qstrCost(data.plane) + qstrCost(data.read180Amp) + qstrCost(data.saveData);
    stringSize += qstrCost(data.timeMag) + qstrCost(data.usePhaseCycle) + qstrCost(data.windowSize);
    
    size_t imageArraySize = 0;
    if (data.magnitudeImage4D.size() > 0) {
        imageArraySize = (size_t)data.magnitudeImage4D.size() *
                         data.magnitudeImage4D[0].size() *
                         data.magnitudeImage4D[0][0].size() *
                         data.magnitudeImage4D[0][0][0].size() * sizeof(double);
    }

    size_t kspaceArraySize = 0;
    if (data.kspaceReordered4D.size() > 0) {
        kspaceArraySize = (size_t)data.kspaceReordered4D.size() *
                          data.kspaceReordered4D[0].size() *
                          data.kspaceReordered4D[0][0].size() *
                          data.kspaceReordered4D[0][0][0].size() * sizeof(std::complex<double>);
    }

    // 4D block overheads:
    // - image dims (4 * uint32) + QByteArray size marker (uint32)
    // - kspace dims (4 * uint32) + QByteArray size marker (uint32)
    const size_t arrayOverhead = (4 * sizeof(quint32) + sizeof(quint32)) * 2;
    
    // Add overhead for serialization (headers, size markers)
    return 12 + (21 * sizeof(double)) + (13 * sizeof(int)) + stringSize +
       arrayOverhead + imageArraySize + kspaceArraySize + 4096;;
}

#ifndef _WIN32
int SharedMemoryManager::getNativeSysVKey() const {
    if (!sharedMemory || !sharedMemory->isAttached()) {
        return -1;
    }
    
    // Qt derives the SysV key as ftok(nativeKey(), 'Q')
    const QString nativeKey = sharedMemory->nativeKey();
    if (nativeKey.isEmpty()) {
        return -1;
    }
    const key_t key = ftok(QFile::encodeName(nativeKey).constData(), 'Q');
    if (key == static_cast<key_t>(-1)) {
        qWarning() << "ftok failed for shared memory key" << nativeKey;
        return -1;
    }

    // Confirm the segment actually exists under this key
    if (shmget(key, 0, 0) == -1) {
        qWarning() << "shmget failed for computed SysV key" << key << "- key unavailable";
        return -1;
    }
    return static_cast<int>(key);
}
#endif

