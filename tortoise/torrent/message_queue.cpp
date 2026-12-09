#include "message_queue.hpp"
#include <mutex>

namespace tortoise {
void MessageQueue::PushMessage(std::unique_ptr<message::Message> message) {
  std::scoped_lock lock(queue_mutex_);
  queue_.push(std::move(message));
}
void MessageQueue::Process() {

  std::queue<std::unique_ptr<message::Message>> queue_copy;
  {
    std::scoped_lock lock(queue_mutex_);
    std::swap(queue_copy, queue_);
  }

#define HANDLE_MESSAGE(type, ...)                                                                                                          \
  case message::MessageType::type: {                                                                                                       \
    const auto &msg = static_cast<const message::type &>(*message);                                                                        \
    (void)msg;                                                                                                                             \
    std::scoped_lock lock(listeners_mutex_);                                                                                               \
    for (auto *listener : listeners_)                                                                                                      \
      listener->On##type(__VA_ARGS__);                                                                                                     \
    break;                                                                                                                                 \
  }

  while (!queue_copy.empty()) {
    const auto &message = queue_copy.front();

    switch (message->type) {
      HANDLE_MESSAGE(HavePiece, msg.piece_index);
      HANDLE_MESSAGE(PieceWritten, msg.piece_index);
      HANDLE_MESSAGE(FilesPrepared);
    }

    queue_copy.pop();
  }
} // namespace tortoise

void MessageQueue::AddListener(Listener *listener) {
  std::scoped_lock lock(listeners_mutex_);
  listeners_.push_back(listener);
}
void MessageQueue::RemoveListener(Listener *listener) {
  std::scoped_lock lock(listeners_mutex_);
  listeners_.remove(listener);
}

} // namespace tortoise
