#include <gtest/gtest.h>

#include "torrent/messages.hpp"

namespace tortoise {
namespace {
class TestListener : public torrent::MessageListener {
public:
  void OnMessage(const torrent::Message &message) override {
    switch (message.type) {
    case torrent::Message::Type::HavePiece:
      have_piece = static_cast<const torrent::HavePiece &>(message).piece_index;
      break;
    case torrent::Message::Type::PieceWritten:
      piece_written = static_cast<const torrent::PieceWritten &>(message).piece_index;
      break;
    case torrent::Message::Type::FilesPrepared:
      files_prepared = true;
      break;
    case torrent::Message::Type::Last:
      break;
    }
  }

  std::uint32_t have_piece = 0;
  std::uint32_t piece_written = 0;
  bool files_prepared = false;
};

TEST(MessageQueue, DispatchesOnlySubscribedMessageTypes) {
  torrent::MessageQueue queue;
  TestListener listener;
  queue.AddListener(&listener, torrent::Message::Type::HavePiece | torrent::Message::Type::FilesPrepared);

  queue.Push(torrent::HavePiece{7});
  queue.Push(torrent::PieceWritten{11});
  queue.Push(torrent::FilesPrepared{});
  queue.Process();

  EXPECT_EQ(listener.have_piece, 7);
  EXPECT_EQ(listener.piece_written, 0);
  EXPECT_TRUE(listener.files_prepared);

  queue.RemoveListener(&listener);
}

TEST(MessageQueue, ListenerReceivesAllMessageTypesByDefault) {
  torrent::MessageQueue queue;
  TestListener listener;
  queue.AddListener(&listener);

  queue.Push(torrent::HavePiece{7});
  queue.Push(torrent::PieceWritten{11});
  queue.Push(torrent::FilesPrepared{});
  queue.Process();

  EXPECT_EQ(listener.have_piece, 7);
  EXPECT_EQ(listener.piece_written, 11);
  EXPECT_TRUE(listener.files_prepared);
}

TEST(MessageQueue, GloballyDisabledMessageTypesAreDropped) {
  torrent::MessageQueue queue;
  TestListener listener;
  queue.AddListener(&listener);
  queue.EnableMessageType(torrent::Message::Type::HavePiece, false);

  queue.Push(torrent::HavePiece{7});
  queue.Process();
  EXPECT_EQ(listener.have_piece, 0);

  queue.EnableMessageType(torrent::Message::Type::HavePiece, true);
  queue.Push(torrent::HavePiece{11});
  queue.Process();
  EXPECT_EQ(listener.have_piece, 11);
}

TEST(MessageQueue, RemovedListenerDoesNotReceiveFurtherMessages) {
  torrent::MessageQueue queue;
  TestListener listener;
  queue.AddListener(&listener);

  queue.Push(torrent::HavePiece{7});
  queue.Process();
  queue.RemoveListener(&listener);

  queue.Push(torrent::HavePiece{11});
  queue.Process();

  EXPECT_EQ(listener.have_piece, 7);
}
} // namespace
} // namespace tortoise
