#pragma once

#include <cstdint>

#include "../util/message_queue.hpp"

namespace tortoise {
namespace torrent {

struct Message {
  enum class Type { HavePiece, PieceWritten, FilesPrepared, Last };

  Message(Type type) : type(type) {}
  virtual ~Message() = default;
  Type type;
};

struct HavePiece : Message {
  HavePiece(std::uint32_t piece_index) : Message(Type::HavePiece), piece_index(piece_index) {}
  std::uint32_t piece_index;
};

struct PieceWritten : Message {
  PieceWritten(std::uint32_t piece_index) : Message(Type::PieceWritten), piece_index(piece_index) {}
  std::uint32_t piece_index;
};

struct FilesPrepared : Message {
  FilesPrepared() : Message(Type::FilesPrepared) {}
};

class MessageListener {
public:
  virtual ~MessageListener() = default;
  virtual void OnHavePiece(std::uint32_t) {}
  virtual void OnPieceWritten(std::uint32_t) {}
  virtual void OnFilesPrepared() {}
};

class MessageQueue : public tortoise::MessageQueue<Message, MessageListener> {
protected:
  void HandleMessage(const Message &message) override;
};
} // namespace torrent
} // namespace tortoise