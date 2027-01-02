// Microsoft::WRL::ComPtr, as much of it as ValEngine uses.
#pragma once
#include <cstddef>
#include <type_traits>
#include <unknwn.h>
#include <utility>

namespace Microsoft::WRL {
    template <class T> class ComPtr;

    // what & gives: the address of the pointer, which is released when it is about to be written
    template <class T> class ComPtrRef {
    public:
        explicit ComPtrRef(ComPtr<T>* p) : p_(p) {}
        operator T**() const { return p_->ReleaseAndGetAddressOf(); }
        operator void**() const { return reinterpret_cast<void**>(p_->ReleaseAndGetAddressOf()); }
        operator ComPtr<T>*() const { return p_; }
        T* operator*() const { return p_->Get(); }
    private:
        ComPtr<T>* p_;
    };

    template <class T> class ComPtr {
    public:
        using InterfaceType = T;
        ComPtr() = default;
        ComPtr(std::nullptr_t) {}
        ComPtr(T* p) : p_(p) { add(); }
        ComPtr(const ComPtr& o) : p_(o.p_) { add(); }
        ComPtr(ComPtr&& o) noexcept : p_(std::exchange(o.p_, nullptr)) {}
        template <class U> requires std::is_convertible_v<U*, T*> ComPtr(const ComPtr<U>& o) : p_(o.Get()) { add(); }
        ~ComPtr() { Reset(); }
        ComPtr& operator=(ComPtr o) noexcept {
            std::swap(p_, o.p_);
            return *this;
        }
        T* Get() const { return p_; }
        T* operator->() const { return p_; }
        T& operator*() const { return *p_; }
        explicit operator bool() const { return p_ != nullptr; }
        ComPtrRef<T> operator&() { return ComPtrRef<T>(this); }
        T* const* GetAddressOf() const { return &p_; }
        T** GetAddressOf() { return &p_; }
        T** ReleaseAndGetAddressOf() {
            Reset();
            return &p_;
        }
        T* Detach() { return std::exchange(p_, nullptr); }
        void Attach(T* p) {
            Reset();
            p_ = p;
        }
        unsigned long Reset() {
            T* p = std::exchange(p_, nullptr);
            return p ? p->Release() : 0;
        }
        template <class U> HRESULT As(ComPtrRef<U> to) const { return p_->QueryInterface(__uuidof(U), to); }
        template <class U> HRESULT As(ComPtr<U>* to) const {
            return p_->QueryInterface(__uuidof(U), reinterpret_cast<void**>(to->ReleaseAndGetAddressOf()));
        }
        HRESULT CopyTo(T** to) const {
            add();
            *to = p_;
            return S_OK;
        }
        friend bool operator==(const ComPtr& a, const ComPtr& b) { return a.p_ == b.p_; }
        friend bool operator==(const ComPtr& a, const T* b) { return a.p_ == b; }
        friend bool operator==(const ComPtr& a, std::nullptr_t) { return !a.p_; }
    private:
        void add() const {
            if (p_) p_->AddRef();
        }
        T* p_ = nullptr;
    };
}

// The one of DXMT only takes plain pointers.
#undef IID_PPV_ARGS
#define IID_PPV_ARGS(to) Microsoft::WRL::iidOf(to), Microsoft::WRL::placeOf(to)
namespace Microsoft::WRL {
    template <class T> IID iidOf(const ComPtrRef<T>&) { return __uuidof(T); }
    template <class T> IID iidOf(T**) { return __uuidof(T); }
    template <class T> void** placeOf(const ComPtrRef<T>& to) { return to; }
    template <class T> void** placeOf(T** to) { return reinterpret_cast<void**>(to); }
}
