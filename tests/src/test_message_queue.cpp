#include <gtest/gtest.h>

#include "session_messages.hpp"
#include "torrent/messages.hpp"

namespace tortoise {
namespace {
class TestListener : public torrent::MessageListener {
public:
  void OnHavePiece(std::uint32_t piece_index) override { have_piece = piece_index; }
  void OnPieceWritten(std::uint32_t piece_index) override { piece_written = piece_index; }
  void OnFilesPrepared() override { files_prepared = true; }

  std::uint32_t have_piece = 0;
  std::uint32_t piece_written = 0;
  bool files_prepared = false;
};

TEST(MessageQueue, DispatchesQueuedMessages) {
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

  queue.RemoveListener(&listener);
}

class SessionTestListener : public session::MessageListener {
public:
  void OnPieceAcquired(event::PieceAcquired event) override { piece_acquired = event.piece_index; }

  std::uint32_t piece_acquired = 0;
};

TEST(SessionMessageQueue, DispatchesPieceAcquired) {
  session::MessageQueue queue;
  SessionTestListener listener;
  queue.AddListener(&listener);

  queue.Push(session::PieceAcquiredMessage{event::PieceAcquired{TorrentHandle{std::weak_ptr<Torrent>{}}, 19}});
  queue.Process();

  EXPECT_EQ(listener.piece_acquired, 19);
  queue.RemoveListener(&listener);
}
} // namespace
} // namespace tortoise
