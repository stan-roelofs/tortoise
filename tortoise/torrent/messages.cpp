#include "messages.hpp"

void tortoise::torrent::MessageQueue::HandleMessage(const Message &message) {
  switch (message.type) {
  case Message::Type::HavePiece:
    for (auto *listener : listeners_)
      listener->OnHavePiece(static_cast<const HavePiece &>(message).piece_index);
    break;
  case Message::Type::PieceWritten:
    for (auto *listener : listeners_)
      listener->OnPieceWritten(static_cast<const PieceWritten &>(message).piece_index);
    break;
  case Message::Type::FilesPrepared:
    for (auto *listener : listeners_)
      listener->OnFilesPrepared();
    break;
  case Message::Type::Last:
    break;
  }
}
