#pragma once

#include <atomic>
#include <memory>

namespace helmboy {

  template <typename T>
  class AtomicSharedPtr {
    public:
      AtomicSharedPtr() noexcept = default;
      explicit AtomicSharedPtr(std::shared_ptr<T> desired) noexcept
          : ptr_(std::move(desired)) {}

      std::shared_ptr<T> load(std::memory_order order = std::memory_order_seq_cst) const noexcept {
  #if defined(__cpp_lib_atomic_shared_ptr) && __cpp_lib_atomic_shared_ptr >= 201711L
        return ptr_.load(order);
  #else
        return std::atomic_load_explicit(&ptr_, order);
  #endif
      }

      void store(std::shared_ptr<T> desired,
                 std::memory_order order = std::memory_order_seq_cst) noexcept {
  #if defined(__cpp_lib_atomic_shared_ptr) && __cpp_lib_atomic_shared_ptr >= 201711L
        ptr_.store(std::move(desired), order);
  #else
        std::atomic_store_explicit(&ptr_, std::move(desired), order);
  #endif
      }

    private:
  #if defined(__cpp_lib_atomic_shared_ptr) && __cpp_lib_atomic_shared_ptr >= 201711L
      std::atomic<std::shared_ptr<T>> ptr_;
  #else
      std::shared_ptr<T> ptr_;
  #endif
  };

} // namespace helmboy
