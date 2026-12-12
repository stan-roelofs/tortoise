#pragma once

#include <cstdint>
#include <list>
#include <memory>
#include <mutex>
#include <queue>
#include <type_traits>
#include <utility>

namespace tortoise {
template <class Message> class MessageQueue {
public:
  using TypeMask = std::underlying_type_t<typename Message::Type>;

private:
  static constexpr TypeMask AllMessageTypes = static_cast<TypeMask>(Message::Type::Last) - 1;

public:
  class Listener {
  public:
    virtual ~Listener() = default;
    virtual void OnMessage(const Message &) {}
  };

  MessageQueue() : message_types_enabled_(AllMessageTypes) {}

  void EnableMessageType(typename Message::Type type, bool enabled) {
    std::scoped_lock lock(queue_mutex_);
    const auto mask = static_cast<TypeMask>(type);
    if (enabled)
      message_types_enabled_ |= mask;
    else
      message_types_enabled_ &= ~mask;
  }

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
      for (const auto &listener_pair : listeners_) {
        if ((listener_pair.second & static_cast<TypeMask>(message->type)) != 0)
          listener_pair.first->OnMessage(*message);
      }
      queue_copy.pop();
    }
  }

  void AddListener(Listener *listener, TypeMask message_types = AllMessageTypes) {
    std::scoped_lock lock(listeners_mutex_);
    listeners_.emplace_back(listener, message_types);
  }
  void RemoveListener(Listener *listener) {
    std::scoped_lock lock(listeners_mutex_);
    listeners_.remove_if([listener](const auto &pair) { return pair.first == listener; });
  }

protected:
  std::recursive_mutex listeners_mutex_;
  std::list<std::pair<Listener *, TypeMask>> listeners_;

  void PushMessage(std::unique_ptr<Message> message) {
    std::scoped_lock lock(queue_mutex_);
    if ((message_types_enabled_ & static_cast<TypeMask>(message->type)) == 0)
      return;

    queue_.push(std::move(message));
  }

private:
  static_assert(std::has_virtual_destructor_v<Message>);

  std::mutex queue_mutex_;
  std::queue<std::unique_ptr<Message>> queue_;
  TypeMask message_types_enabled_;
};
} // namespace tortoise