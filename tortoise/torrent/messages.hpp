#pragma once

#include <cstdint>

#include "../util/message_queue.hpp"

namespace tortoise {
namespace torrent {
struct Message {
  enum Type {
    HavePiece = (1 << 0),
    PieceWritten = (1 << 1),
    FilesPrepared = (1 << 2),
    HaveAllPieces = (1 << 3),

    Last = (1 << 4)
  };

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

struct HaveAllPieces : Message {
  HaveAllPieces() : Message(Type::HaveAllPieces) {}
};

using MessageQueue = tortoise::MessageQueue<Message>;
using MessageListener = MessageQueue::Listener;
} // namespace torrent
} // namespace tortoise
