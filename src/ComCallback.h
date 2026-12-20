#pragma once

#include <unknwn.h>
#include <atomic>
#include <type_traits>
#include <utility>
#include <wrl.h>

template <typename T>
struct InvokeTraits;

template <typename ClassType, typename... Args>
struct InvokeTraits<HRESULT (STDMETHODCALLTYPE ClassType::*)(Args...)> {
    template <typename Interface, typename Func>
    class Impl final : public Interface {
    public:
        explicit Impl(Func&& func) : func_(std::forward<Func>(func)) {}

        HRESULT STDMETHODCALLTYPE QueryInterface(REFIID riid, void** ppvObject) override {
            if (!ppvObject) return E_POINTER;
            if (riid == IID_IUnknown) {
                *ppvObject = static_cast<Interface*>(this);
                AddRef();
                return S_OK;
            }
            *ppvObject = nullptr;
            return E_NOINTERFACE;
        }

        ULONG STDMETHODCALLTYPE AddRef() override {
            return ++refCount_;
        }

        ULONG STDMETHODCALLTYPE Release() override {
            ULONG count = --refCount_;
            if (count == 0) delete this;
            return count;
        }

        HRESULT STDMETHODCALLTYPE Invoke(Args... args) override {
            return func_(args...);
        }

    private:
        std::atomic<ULONG> refCount_{1};
        Func func_;
    };
};

template <typename Interface, typename Func>
Microsoft::WRL::ComPtr<Interface> MakeCallback(Func&& func) {
    using ImplType = typename InvokeTraits<decltype(&Interface::Invoke)>::template Impl<Interface, std::decay_t<Func>>;
    Microsoft::WRL::ComPtr<Interface> ptr;
    ptr.Attach(new ImplType(std::forward<Func>(func)));
    return ptr;
}
