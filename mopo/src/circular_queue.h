/* Copyright 2025 Marc Scheffer
 *
 * mopo is free software: you can redistribute it and/or modify
 * it under the terms of the GNU General Public License as published by
 * the Free Software Foundation, either version 3 of the License, or
 * (at your option) any later version.
 *
 * This work is based on bepzi's Helm project, <https://github.com/bepzi/helm>,
 * itself based on Matt Tytel's Helm <https://tytel.org/helm/>
 *
 * mopo is distributed in the hope that it will be useful,

 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
 * GNU General Public License for more details.
 *
 * You should have received a copy of the GNU General Public License
 * along with mopo.  If not, see <http://www.gnu.org/licenses/>.
 */

#pragma once
#ifndef CIRCULAR_QUEUE_H
#define CIRCULAR_QUEUE_H

/**
 * @file circular_queue.h
 * @brief Lock-free SPSC circular queue for real-time audio processing.
 */

#include "processor.h"
#include "utils.h"

#include <atomic>
#include <concepts>
#include <cstddef>
#include <memory>

namespace mopo {

  template <std::copyable T> requires std::equality_comparable<T>
  class CircularQueue {
    public:
      class iterator {
        public:
          iterator(T* pointer, T* front, T* end)
            : pointer_(pointer), front_(front), end_(end) { }

          inline void increment() {
            if (pointer_ == end_)
              pointer_ = front_;
            else
              ++pointer_;
          }

          // Standard C++ pre-increment semantics
          iterator& operator++() {
            increment();
            return *this;
          }

          // Standard C++ post-increment semantics
          iterator operator++(int) {
            iterator iter = *this;
            increment();
            return iter;
          }

          T& operator*() const { return *pointer_; }
          T* operator->() const { return pointer_; }
          T* get() const { return pointer_; }

          auto operator<=>(const iterator& rhs) const = default;

        protected:
          T* pointer_;
          T* front_;
          T* end_;
      };

      explicit CircularQueue(int capacity)
        : data_(std::make_unique<T[]>(capacity + 1)),
          capacity_(capacity + 1),
          start_(0),
          end_(0) {
        MOPO_ASSERT(capacity > 0);
      }

      CircularQueue() : data_(nullptr), capacity_(0), start_(0), end_(0) { }

      // Prevent accidental shallow copies of the atomic/buffer state
      CircularQueue(const CircularQueue&) = delete;
      CircularQueue& operator=(const CircularQueue&) = delete;
      CircularQueue(CircularQueue&&) = default;
      CircularQueue& operator=(CircularQueue&&) = default;
      ~CircularQueue() = default;

      void reserve(int capacity) {
        MOPO_ASSERT(capacity > 0);
        capacity_ = capacity + 1;
        data_ = std::make_unique<T[]>(capacity_);
        start_.store(0, std::memory_order_release);
        end_.store(0, std::memory_order_release);
      }

      T& operator[](std::size_t index) {
        int current_start = start_.load(std::memory_order_acquire);
        return data_[(current_start + static_cast<int>(index)) % capacity_];
      }

      const T& operator[](std::size_t index) const {
        int current_start = start_.load(std::memory_order_acquire);
        return data_[(current_start + static_cast<int>(index)) % capacity_];
      }

      /**
       * @brief Thread-safe SPSC push to back.
       * @return True if inserted, false if the queue is full.
       */
      bool push_back(T entry) {
        int current_end = end_.load(std::memory_order_relaxed);
        int next_end = (current_end + 1) % capacity_;

        // Check if queue is full
        if (next_end == start_.load(std::memory_order_acquire))
          return false;

        data_[current_end] = std::move(entry);
        end_.store(next_end, std::memory_order_release);
        return true;
      }

      /**
       * @brief Thread-safe SPSC pop from front.
       * Caller must ensure the queue is not empty before calling.
       */
      T pop_front() {
        int current_start = start_.load(std::memory_order_relaxed);
        MOPO_ASSERT(current_start != end_.load(std::memory_order_acquire));

        T result = std::move(data_[current_start]);
        start_.store((current_start + 1) % capacity_, std::memory_order_release);
        return result;
      }

      /**
       * @brief Single-threaded / non-concurrent operations below.
       * Do not call concurrently with producer/consumer threads.
       */
      T pop_back() {
        int current_end = end_.load(std::memory_order_acquire);
        MOPO_ASSERT(current_end != start_.load(std::memory_order_acquire));

        int new_end = (current_end - 1 + capacity_) % capacity_;
        end_.store(new_end, std::memory_order_release);
        return std::move(data_[new_end]);
      }

      void push_front(T entry) {
        int current_start = start_.load(std::memory_order_acquire);
        int new_start = (current_start - 1 + capacity_) % capacity_;
        MOPO_ASSERT(new_start != end_.load(std::memory_order_acquire));

        data_[new_start] = std::move(entry);
        start_.store(new_start, std::memory_order_release);
      }

      void removeAt(int index) {
        int current_start = start_.load(std::memory_order_acquire);
        int current_end = end_.load(std::memory_order_acquire);
        int i = (index + current_start) % capacity_;
        int new_end = (current_end - 1 + capacity_) % capacity_;

        while (i != new_end) {
          int next = (i + 1) % capacity_;
          data_[i] = std::move(data_[next]);
          i = next;
        }
        end_.store(new_end, std::memory_order_release);
      }

      void remove(const T& entry) {
        int current_start = start_.load(std::memory_order_acquire);
        int current_end = end_.load(std::memory_order_acquire);

        for (int i = current_start; i != current_end; i = (i + 1) % capacity_) {
          if (data_[i] == entry) {
            removeAt((i - current_start + capacity_) % capacity_);
            return;
          }
        }
      }

      void removeAll(const T& entry) {
        int current_start = start_.load(std::memory_order_acquire);
        int current_end = end_.load(std::memory_order_acquire);

        for (int i = current_start; i != current_end; ) {
          if (data_[i] == entry) {
            removeAt((i - current_start + capacity_) % capacity_);
            current_end = end_.load(std::memory_order_acquire);
            // Do not advance `i` because the next element shifted into position `i`
          }
          else {
            i = (i + 1) % capacity_;
          }
        }
      }

      iterator erase(iterator& iter) {
        int index = static_cast<int>(iter.get() - data_.get());
        int current_start = start_.load(std::memory_order_acquire);
        removeAt((index - current_start + capacity_) % capacity_);
        return iter;
      }

      int count(const T& entry) const {
        int number = 0;
        int current_start = start_.load(std::memory_order_acquire);
        int current_end = end_.load(std::memory_order_acquire);

        for (int i = current_start; i != current_end; i = (i + 1) % capacity_) {
          if (data_[i] == entry)
            ++number;
        }
        return number;
      }

      void clear() {
        start_.store(0, std::memory_order_release);
        end_.store(0, std::memory_order_release);
      }

      T front() const {
        int current_start = start_.load(std::memory_order_acquire);
        return data_[current_start];
      }

      T back() const {
        int current_end = end_.load(std::memory_order_acquire);
        return data_[(current_end - 1 + capacity_) % capacity_];
      }

      int size() const {
        if (capacity_ == 0)
          return 0;
        int current_start = start_.load(std::memory_order_acquire);
        int current_end = end_.load(std::memory_order_acquire);
        return (current_end - current_start + capacity_) % capacity_;
      }

      bool empty() const {
        return start_.load(std::memory_order_acquire) == end_.load(std::memory_order_acquire);
      }

      bool full() const {
        if (capacity_ == 0)
          return true;
        int current_end = end_.load(std::memory_order_acquire);
        return ((current_end + 1) % capacity_) == start_.load(std::memory_order_acquire);
      }

      iterator begin() const {
        int current_start = start_.load(std::memory_order_acquire);
        return iterator(data_.get() + current_start, data_.get(), data_.get() + (capacity_ - 1));
      }

      iterator end() const {
        int current_end = end_.load(std::memory_order_acquire);
        return iterator(data_.get() + current_end, data_.get(), data_.get() + (capacity_ - 1));
      }

    private:
      std::unique_ptr<T[]> data_;
      int capacity_;
      std::atomic<int> start_;
      std::atomic<int> end_;
  };
} // namespace mopo

#endif // CIRCULAR_QUEUE_H
