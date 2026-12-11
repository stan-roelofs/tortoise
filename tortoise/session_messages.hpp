#pragma once

#include <utility>

#include <tortoise/event.hpp>

#include "util/message_queue.hpp"

namespace tortoise {
namespace session {
struct Message {
  enum class Type { TorrentError, TorrentStatusChanged, PeerStatusChanged, PieceAcquired, Last };

  explicit Message(Type type) : type(type) {}
  virtual ~Message() = default;
  Type type;
};

struct TorrentErrorMessage : Message {
  explicit TorrentErrorMessage(event::TorrentError event) : Message(Type::TorrentError), event(std::move(event)) {}
  event::TorrentError event;
};

struct TorrentStatusChangedMessage : Message {
  explicit TorrentStatusChangedMessage(event::TorrentStatusChanged event)
      : Message(Type::TorrentStatusChanged), event(std::move(event)) {}
  event::TorrentStatusChanged event;
};

struct PeerStatusChangedMessage : Message {
  explicit PeerStatusChangedMessage(event::PeerStatusChanged event) : Message(Type::PeerStatusChanged), event(std::move(event)) {}
  event::PeerStatusChanged event;
};

struct PieceAcquiredMessage : Message {
  explicit PieceAcquiredMessage(event::PieceAcquired event) : Message(Type::PieceAcquired), event(std::move(event)) {}
  event::PieceAcquired event;
};

class MessageListener {
public:
  virtual ~MessageListener() = default;
  virtual void OnTorrentError(event::TorrentError) {}
  virtual void OnTorrentStatusChanged(event::TorrentStatusChanged) {}
  virtual void OnPeerStatusChanged(event::PeerStatusChanged) {}
  virtual void OnPieceAcquired(event::PieceAcquired) {}
};

class MessageQueue : public tortoise::MessageQueue<Message, MessageListener> {
protected:
  void HandleMessage(const Message &message) override {
    switch (message.type) {
    case Message::Type::TorrentError:
      for (auto *listener : listeners_)
        listener->OnTorrentError(static_cast<const TorrentErrorMessage &>(message).event);
      break;
    case Message::Type::TorrentStatusChanged:
      for (auto *listener : listeners_)
        listener->OnTorrentStatusChanged(static_cast<const TorrentStatusChangedMessage &>(message).event);
      break;
    case Message::Type::PeerStatusChanged:
      for (auto *listener : listeners_)
        listener->OnPeerStatusChanged(static_cast<const PeerStatusChangedMessage &>(message).event);
      break;
    case Message::Type::PieceAcquired:
      for (auto *listener : listeners_)
        listener->OnPieceAcquired(static_cast<const PieceAcquiredMessage &>(message).event);
      break;
    case Message::Type::Last:
      break;
    }
  }
};
} // namespace session
} // namespace tortoise
