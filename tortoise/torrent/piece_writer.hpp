#ifndef TORTOISE_PIECE_WRITER_HPP
#define TORTOISE_PIECE_WRITER_HPP

#include <condition_variable>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <mutex>
#include <queue>
#include <stop_token>
#include <thread>

#include <tortoise/metainfo.hpp>

#include "../util/util.hpp"
#include "bitfield.hpp"
#include "messages.hpp"

namespace tortoise {
class PieceWriter final {
public:
  /*!
   * \brief Creates a new PieceWriter.
   * \param message_queue Message queue to push messages to
   * \param metainfo The metainfo of the torrent.
   * \param output_path The path to the output directory.
   * \param bitfield The bitfield representing the availability of pieces.
   */
  PieceWriter(torrent::MessageQueue &message_queue, std::shared_ptr<const Metainfo> metainfo, const std::filesystem::path &output_path,
              Bitfield &bitfield);
  ~PieceWriter();

  /*! \brief Writes a piece that was downloaded from a peer to the filesystem.
   *
   * \param piece_index The index of the piece to write.
   * \param data The data of the piece to write.
   */
  void WritePiece(std::uint32_t piece_index, std::shared_ptr<const ByteVector> data);

private:
  enum class State {
    Preparing, // Preparing files for writing, this includes reading existing files to determine which pieces are already downloaded
    Writing,   // Writing pieces to files
    Done,      // All pieces have been written, no more work to do
    Error      // An unrecoverable error has occured
  };

  struct Piece {
    std::uint32_t index;
    std::shared_ptr<const ByteVector> data;
  };
  std::condition_variable pieces_cv_;
  std::mutex pieces_mutex_;
  std::queue<Piece> pieces_queue_;

  struct FileInfo {
    FileInfo(std::fstream &&s, Metainfo::File i) : stream(std::move(s)), info(i) {}
    std::fstream stream;
    Metainfo::File info;
  };

  struct FilePiece {
    std::shared_ptr<FileInfo> file;
    std::size_t offset;
    std::size_t length;
  };

  void Run(std::stop_token token);
  void Error(const std::string &error);
  void Flush();
  void Stop();

  void SetState(State state);
  State GetState() const;
  void State_Prepare(const std::stop_token &stop_token);
  void State_Write(const std::stop_token &stop_token);

  bool PrepareFileStreams(const std::stop_token &stop_token);
  bool PrepareFilePieces(const std::stop_token &stop_token);
  bool ReadExistingData(const std::stop_token &stop_token);

  torrent::MessageQueue &message_queue_;
  const std::shared_ptr<const Metainfo> metainfo_;
  const std::filesystem::path output_path_;
  Bitfield &bitfield_;
  mutable std::mutex state_mutex_;
  State state_;

  std::vector<std::shared_ptr<FileInfo>> files_;
  std::vector<std::vector<FilePiece>> piece_to_file_;

  std::jthread thread_;
};
} // namespace tortoise

#endif