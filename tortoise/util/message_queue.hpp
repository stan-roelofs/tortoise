#pragma once

#include <list>
#include <memory>
#include <mutex>
#include <queue>
#include <type_traits>
#include <utility>

namespace tortoise {
template <class Message, class Listener> class MessageQueue {
public:
  template <class M> void Push(M &&message) {
    static_assert(std::is_base_of_v<Message, std::remove_cvref_t<M>>);
    PushMessage(std::make_unique<std::remove_cvref_t<M>>(std::forward<M>(message)));
  }

  void Process() {
    std::queue<std::unique_ptr<Message>> queue_copy;
    {
      std::scoped_lock lock(queue_mutex_);
      std::swap(queue_copy, queue_);
    }

    while (!queue_copy.empty()) {
      const auto &message = queue_copy.front();
      std::scoped_lock lock(listeners_mutex_);
      HandleMessage(*message);
      queue_copy.pop();
    }
  }

  void AddListener(Listener *listener) {
    std::scoped_lock lock(listeners_mutex_);
    listeners_.push_back(listener);
  }
  void RemoveListener(Listener *listener) {
    std::scoped_lock lock(listeners_mutex_);
    listeners_.remove(listener);
  }

protected:
  virtual void HandleMessage(const Message &message) = 0;
  std::recursive_mutex listeners_mutex_;
  std::list<Listener *> listeners_;

  void PushMessage(std::unique_ptr<Message> message) {
    std::scoped_lock lock(queue_mutex_);
    queue_.push(std::move(message));
  }

private:
  static_assert(std::has_virtual_destructor_v<Message>);

  std::mutex queue_mutex_;
  std::queue<std::unique_ptr<Message>> queue_;
};
} // namespace tortoise