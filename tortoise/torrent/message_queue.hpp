#pragma once

#include <list>
#include <memory>
#include <mutex>
#include <queue>

namespace tortoise {
namespace message {
enum class MessageType { HavePiece, PieceWritten, FilesPrepared };

struct Message {
  Message(MessageType type) : type(type) {}
  MessageType type;
};

struct HavePiece : Message {
  HavePiece(std::uint32_t piece_index) : Message(MessageType::HavePiece), piece_index(piece_index) {}
  std::uint32_t piece_index;
};

struct PieceWritten : Message {
  PieceWritten(std::uint32_t piece_index) : Message(MessageType::PieceWritten), piece_index(piece_index) {}
  std::uint32_t piece_index;
};

struct FilesPrepared : Message {
  FilesPrepared() : Message(MessageType::FilesPrepared) {}
};
} // namespace message

class MessageQueue {
public:
  class Listener {
  public:
    virtual void OnHavePiece(std::uint32_t) {}
    virtual void OnPieceWritten(std::uint32_t) {}
    virtual void OnFilesPrepared() {}
  };

  template <class M> void Push(M &&message) { PushMessage(std::make_unique<M>(std::forward<M>(message))); }

  void Process();
  void AddListener(Listener *listener);
  void RemoveListener(Listener *listener);

private:
  void PushMessage(std::unique_ptr<message::Message> message);

  std::mutex queue_mutex_;
  std::queue<std::unique_ptr<message::Message>> queue_;
  std::mutex listeners_mutex_;
  std::list<Listener *> listeners_;
};
} // namespace tortoise