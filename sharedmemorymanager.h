#ifndef SHAREDMEMORYMANAGER_H
#define SHAREDMEMORYMANAGER_H

#include <QString>
#include <QSharedMemory>
#include <QSystemSemaphore>
#include <QMutex>
#include <memory>
#include <complex>
#include "mwdata.h"

#ifdef _WIN32
#include <windows.h>
#endif

typedef QVector<QVector<QVector<QVector<double>>>> RealVector4D;
typedef QVector<QVector<QVector<QVector<std::complex<double>>>>> ComplexVector4D;

/**
 * @struct SharedMemoryLayout
 * @brief Binary layout for shared memory data
 * 
 * This struct defines the exact memory layout used for sharing data
 * between the C++ application and Python scripts. All data is serialized
 * in a consistent format.
 */
struct SharedMemoryLayout {
    // Metadata
    uint32_t magicNumber;      // Validation: 0xDEADBEEF
    uint32_t version;          // Layout version for compatibility
    uint32_t dataSize;         // Total size of the data section
    
    // Dimensions for the 4D image array
    uint32_t dimT, dimZ, dimY, dimX;
    
    // Simple scalar parameters (doubles and ints are directly stored)
    // The actual data follows immediately after this header
};

/**
 * @class SharedMemoryManager
 * @brief Manages shared memory segments for inter-process data exchange
 * 
 * Platform-specific implementation:
 * - Windows: Uses Win32 CreateFileMappingW/MapViewOfFile with predictable names
 * - Linux: Uses QSharedMemory (SysV IPC) 
 * 
 * This ensures Python plugins can reliably attach on both platforms.
 */
class SharedMemoryManager {
public:
    SharedMemoryManager();
    ~SharedMemoryManager();

    /**
     * @brief Create and initialize a shared memory segment
     * @param memoryHandle Unique identifier for the shared memory (e.g., "ciscview_shm")
     * @param size Size in bytes to allocate
     * @return true on success, false otherwise
     */
    bool createSharedMemory(const QString& memoryHandle, size_t size);

    /**
     * @brief Attach to an existing shared memory segment
     * @param memoryHandle Identifier for the shared memory
     * @return true on success, false otherwise
     */
    bool attachSharedMemory(const QString& memoryHandle);

    /**
     * @brief Detach from the shared memory segment
     */
    void detach();

    /**
     * @brief Write MWdata to shared memory
     * @param data The MWdata to serialize and store
     * @return true on success, false otherwise
     */
    bool writeMWdataToSharedMemory(const MWdata& data);

    /**
     * @brief Read MWdata from shared memory
     * @param data Reference to MWdata to populate from shared memory
     * @return true on success, false otherwise
     */
    bool readMWdataFromSharedMemory(MWdata& data);

    /**
     * @brief Lock the semaphore for exclusive access
     * @return true on success, false otherwise
     */
    bool lockSemaphore();

    /**
     * @brief Unlock the semaphore
     * @return true on success, false otherwise
     */
    bool unlockSemaphore();

    /**
     * @brief Get the identifier of the current shared memory
     */
    QString getMemoryHandle() const { return currentHandle; }

    /**
     * @brief Get the native SysV key (Linux only)
     * @return The key value, or -1 if not available
     */
#ifndef _WIN32
    int getNativeSysVKey() const;
#endif

    /**
     * @brief Check if shared memory is currently attached
     */
    bool isAttached() const;

    /**
     * @brief Get required size for storing MWdata in shared memory
     */
    static size_t getRequiredSize(const MWdata& data);
    
    /**
     * @brief Get the predictable mapping name for Python (Windows only)
     * @return e.g., "Global\\CiscView_my_plugin"
     */
    QString getMappingName() const;

private:
#ifdef _WIN32
    // Windows: Native Win32 shared memory
    HANDLE hMapFile;
    void* pBuffer;
    HANDLE hMutex;  // Use Win32 mutex instead of QSystemSemaphore
    QString mappingNameWin;
#else
    // Linux: QSharedMemory (SysV IPC)
    std::unique_ptr<QSharedMemory> sharedMemory;
    std::unique_ptr<QSystemSemaphore> semaphore;
#endif
    
    size_t bufferSize;       // Size of shared memory (both platforms)
    QString currentHandle;
    QMutex localMutex;       // For thread safety within the process

    /**
     * @brief Serialize MWdata to a flat byte buffer
     */
    QByteArray serializeMWdata(const MWdata& data);

    /**
     * @brief Deserialize MWdata from a flat byte buffer
     */
    bool deserializeMWdata(const QByteArray& buffer, MWdata& data);

    /**
     * @brief Convert 4D vector to flat array with metadata
     */
    QByteArray serialize4DArray(const RealVector4D& data, uint32_t& dimT, uint32_t& dimZ, uint32_t& dimY, uint32_t& dimX);

    /**
     * @brief Convert flat array back to 4D vector
     */
    RealVector4D deserialize4DArray(const double* data, uint32_t dimT, uint32_t dimZ, uint32_t dimY, uint32_t dimX);

    /**
     * @brief Convert complex 4D vector to flat array with metadata
     */
    QByteArray serializeComplex4DArray(const ComplexVector4D& data, uint32_t& dimT, uint32_t& dimZ, uint32_t& dimY, uint32_t& dimX);

    /**
     * @brief Convert flat array back to complex 4D vector
     */
    ComplexVector4D deserializeComplex4DArray(const void* data, uint32_t dimT, uint32_t dimZ, uint32_t dimY, uint32_t dimX);
};

#endif // SHAREDMEMORYMANAGER_H
