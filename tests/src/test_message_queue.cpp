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
} // namespace
} // namespace tortoise
