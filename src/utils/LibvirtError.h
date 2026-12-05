#pragma once
#include <QString>
#include <libvirt/libvirt.h>

namespace stellar::utils {

class LibvirtError {
public:
    static QString lastError();
    static QString message(const QString &context);
};

template <typename T, void (*FreeFn)(T)> class LibvirtPtr {
public:
    LibvirtPtr() = default;
    explicit LibvirtPtr(T ptr) : m_ptr(ptr) {}
    ~LibvirtPtr() { reset(); }
    LibvirtPtr(const LibvirtPtr &) = delete;
    LibvirtPtr &operator=(const LibvirtPtr &) = delete;
    LibvirtPtr(LibvirtPtr &&other) noexcept : m_ptr(other.m_ptr) { other.m_ptr = nullptr; }
    LibvirtPtr &operator=(LibvirtPtr &&other) noexcept {
        if (this != &other) {
            reset();
            m_ptr = other.m_ptr;
            other.m_ptr = nullptr;
        }
        return *this;
    }
    T get() const { return m_ptr; }
    T release() {
        T p = m_ptr;
        m_ptr = nullptr;
        return p;
    }
    void reset(T ptr = nullptr) {
        if (m_ptr) {
            FreeFn(m_ptr);
        }
        m_ptr = ptr;
    }
    explicit operator bool() const { return m_ptr != nullptr; }

private:
    T m_ptr = nullptr;
};

inline void freeDomain(virDomainPtr p) { if (p) virDomainFree(p); }
inline void freeConnect(virConnectPtr p) { if (p) virConnectClose(p); }
inline void freeStoragePool(virStoragePoolPtr p) { if (p) virStoragePoolFree(p); }
inline void freeStorageVol(virStorageVolPtr p) { if (p) virStorageVolFree(p); }
inline void freeNetwork(virNetworkPtr p) { if (p) virNetworkFree(p); }
inline void freeSnapshot(virDomainSnapshotPtr p) { if (p) virDomainSnapshotFree(p); }

using DomainPtr = LibvirtPtr<virDomainPtr, freeDomain>;
using ConnectPtr = LibvirtPtr<virConnectPtr, freeConnect>;
using StoragePoolPtr = LibvirtPtr<virStoragePoolPtr, freeStoragePool>;
using StorageVolPtr = LibvirtPtr<virStorageVolPtr, freeStorageVol>;
using NetworkPtr = LibvirtPtr<virNetworkPtr, freeNetwork>;
using SnapshotPtr = LibvirtPtr<virDomainSnapshotPtr, freeSnapshot>;

} // namespace stellar::utils
