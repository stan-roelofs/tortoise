#include "piece_writer.hpp"

#include <cassert>
#include <cstring>
#include <filesystem>
#include <format>
#include <ios>
#include <mutex>
#include <set>

#include <tortoise/exception.hpp>

#include "../util/hash.hpp"
#include "../util/log.hpp"

namespace {
const std::string log_tag = "PieceWriter";
const std::ios::openmode mode = std::ios::in | std::ios::out | std::ios::binary;
} // namespace

namespace tortoise {
PieceWriter::PieceWriter(torrent::MessageQueue &message_queue, std::shared_ptr<const Metainfo> metainfo,
                         const std::filesystem::path &output_path, Bitfield &bitfield)
    : message_queue_(message_queue), metainfo_(std::move(metainfo)), output_path_(std::move(output_path)), bitfield_(bitfield),
      state_(State::Preparing) {
  if (!metainfo_ || metainfo_->files.empty())
    throw InvalidArgumentException("Invalid metainfo");

  thread_ = std::jthread([this](std::stop_token stop_token) { Run(stop_token); });
}

PieceWriter::~PieceWriter() {
  Stop();
  pieces_cv_.notify_all();

  if (thread_.joinable())
    thread_.join();
  Flush();
}

void PieceWriter::WritePiece(std::uint32_t piece_index, std::shared_ptr<const ByteVector> data) {
  if (!data || piece_index >= bitfield_.Size()) {
    throw InvalidArgumentException("Invalid piece index or data");
  }

  if (bitfield_.HasPiece(piece_index)) {
    LOG_WARN(log_tag, std::format("Already have piece %u, not adding it to the queue", piece_index));
    return;
  }

  LOG_DEBUG(log_tag, std::format("Scheduling piece {} for writing", piece_index));
  std::scoped_lock lock(pieces_mutex_);
  pieces_queue_.emplace(piece_index, std::move(data));
  pieces_cv_.notify_one();
}

PieceWriter::State PieceWriter::GetState() const {
  std::scoped_lock lock(state_mutex_);
  return state_;
}

void PieceWriter::SetState(State state) {
  std::scoped_lock lock(state_mutex_);
  if (state_ == state)
    return;
  LOG_INFO(log_tag, std::format("State changed from {} to {}", static_cast<int>(state_), static_cast<int>(state)));
  state_ = state;
}

void PieceWriter::Error(const std::string &error) {
  LOG_ERROR(log_tag, error);
  SetState(State::Error);
  Stop();
}

void PieceWriter::Run(std::stop_token stop_token) {
  while (!stop_token.stop_requested()) {
    switch (GetState()) {
    case State::Preparing:
      State_Prepare(stop_token);
      break;
    case State::Writing:
      State_Write(stop_token);
      break;
    case State::Done:
    case State::Error:
      Stop();
      break;
    }
  }
}
void PieceWriter::Flush() {
  LOG_INFO(log_tag, std::format("Flushing {} files", files_.size()));
  for (auto &file : files_)
    file->stream.flush();
}
void PieceWriter::Stop() {
  LOG_INFO(log_tag, "Stopping");
  thread_.request_stop();
}

static bool CreateDirectories(const std::filesystem::path &path) {
  LOG_INFO(log_tag, std::format("Creating directories for {}", path.string()));
  const auto parent = path.parent_path();
  if (parent.empty())
    return true;
  std::error_code ec;
  std::filesystem::create_directories(path, ec);
  if (ec) {
    LOG_ERROR(log_tag, std::format("Creating directories failed {}: {}", parent.string(), ec.message()));
    return false;
  }
  return true;
}

void PieceWriter::State_Prepare(const std::stop_token &stop_token) {
  LOG_INFO(log_tag, "Preparing files for writing");
  piece_to_file_.resize(metainfo_->pieces.size());

  if (!PrepareFileStreams(stop_token)) {
    LOG_ERROR(log_tag, "Preparing file streams failed or thread was stopped");
    SetState(State::Error);
    return;
  }

  if (!PrepareFilePieces(stop_token)) {
    LOG_ERROR(log_tag, "Preparing file pieces failed or thread was stopped");
    SetState(State::Error);
    return;
  }

  if (!ReadExistingData(stop_token)) {
    LOG_ERROR(log_tag, "Reading existing data failed or thread was stopped");
    SetState(State::Error);
    return;
  }
  message_queue_.Push(torrent::FilesPrepared{});

  if (bitfield_.Complete()) {
    LOG_INFO(log_tag, "All pieces already downloaded");
    SetState(State::Done);
    message_queue_.Push(torrent::HaveAllPieces{});
    Stop();
    return;
  }

  SetState(State::Writing);
}

void PieceWriter::State_Write(const std::stop_token &stop_token) {
  std::unique_lock lock(pieces_mutex_);
  pieces_cv_.wait(lock);

  while (!pieces_queue_.empty() && !stop_token.stop_requested()) {
    auto piece = pieces_queue_.front();
    pieces_queue_.pop();
    lock.unlock();

    std::size_t data_offset = 0;
    for (auto &filepiece : piece_to_file_.at(piece.index)) {
      LOG_INFO(log_tag,
               std::format("Writing piece {} to file {} at offset {}", piece.index, filepiece.file->info.path.string(), filepiece.offset));
      filepiece.file->stream.seekp(filepiece.offset);

      const std::size_t piece_size = piece.data->size();
      if (data_offset + filepiece.length > piece_size) {
        LOG_ERROR(log_tag, std::format("Invalid piece data"));
        throw Exception("Internal error");
      }

      // TODO: write in small chunks such that this doesn't block for too long...
      if (!filepiece.file->stream.write((char *)piece.data->data() + data_offset, filepiece.length)) {
        Error(std::format("Writing data to file {} failed", filepiece.file->info.path.string()));
        SetState(State::Error);
        return;
      }
      message_queue_.Push(torrent::PieceWritten{piece.index});
      data_offset += filepiece.length;

      if (stop_token.stop_requested())
        break;
    }

    lock.lock();
  }

  if (bitfield_.Complete()) {
    Flush();
    SetState(State::Done);
    message_queue_.Push(torrent::HaveAllPieces{});
    Stop();
  }
}
bool PieceWriter::PrepareFileStreams(const std::stop_token &stop_token) {
  assert(files_.empty());
  files_.reserve(metainfo_->files.size());

  // Check disk space
  std::uint64_t total_size = 0;
  for (const auto &file : metainfo_->files)
    total_size += file.length;
  std::error_code ec;
  const auto space_info = std::filesystem::space(output_path_, ec);
  if (ec) {
    Error(std::format("Checking disk space failed: {}", ec.message()));
    return false;
  }
  if (space_info.available < total_size) {
    Error(std::format("Not enough disk space available. Required: {}, Available: {}", total_size, space_info.available));
    return false;
  }

  // Prepare files/directories
  for (const auto &file : metainfo_->files) {
    if (!CreateDirectories(file.path)) {
      Error(std::format("Creating directories failed for {}", file.path.string()));
      return false;
    }

    files_.emplace_back(std::make_shared<FileInfo>(std::fstream(file.path, mode), file));
    if (stop_token.stop_requested())
      return false;
  }
  return true;
}

bool PieceWriter::PrepareFilePieces(const std::stop_token &stop_token) {
  std::size_t current_file = 0;
  std::size_t current_file_size_left = metainfo_->files[current_file].length;
  for (std::size_t piece_index = 0; piece_index < metainfo_->pieces.size(); ++piece_index) {
    std::size_t piece_size_left = metainfo_->piece_length;
    do {
      FilePiece filepiece;
      filepiece.file = files_.at(current_file);
      filepiece.offset = metainfo_->files.at(current_file).length - current_file_size_left;
      filepiece.length = std::min(current_file_size_left, piece_size_left);

      piece_size_left -= filepiece.length;
      current_file_size_left -= filepiece.length;

      piece_to_file_[piece_index].push_back(filepiece);

      if (current_file_size_left == 0) {
        ++current_file;
        if (current_file == metainfo_->files.size())
          break;
        current_file_size_left = metainfo_->files.at(current_file).length;
      }

      if (stop_token.stop_requested())
        return false;

    } while (piece_size_left > 0 && current_file != metainfo_->files.size());
  }

  return !stop_token.stop_requested();
}

bool PieceWriter::ReadExistingData(const std::stop_token &stop_token) {
  // TODO: this takes a lot of time, consider splitting the work over multiple threads

  std::set<FileInfo *> files_to_create;
  ByteVector piece_data(metainfo_->piece_length);

  for (std::size_t piece_index = 0; piece_index < piece_to_file_.size(); ++piece_index) {
    const auto &file_pieces = piece_to_file_.at(piece_index);
    std::size_t data_offset = 0;
    bool good = true;
    for (const auto &file_piece : file_pieces) {
      auto &stream = file_piece.file->stream;
      stream.seekg(file_piece.offset);
      stream.read(reinterpret_cast<char *>(piece_data.data() + data_offset), static_cast<std::streamsize>(file_piece.length));
      if (!stream.good()) {
        LOG_DEBUG(log_tag, std::format("Failed to read part of piece {}", piece_index));
        stream.clear();
        good = false;
        files_to_create.insert(file_piece.file.get());
        break;
      }
      data_offset += file_piece.length;
    }

    if (!good)
      continue;

    const auto hash = hash::CreateSHA1(piece_data.data(), data_offset);
    if (memcmp(hash.data(), metainfo_->pieces.at(piece_index).data(), hash.size()) != 0) {
      LOG_WARN(log_tag, std::format("Reading piece {} failed due to hash mismatch", piece_index));
      continue;
    }

    LOG_INFO(log_tag, std::format("Successfully read existing data for piece {} and validated hash", piece_index));
    bitfield_.SetHavePiece(static_cast<std::uint32_t>(piece_index));
    message_queue_.Push(torrent::HavePiece{static_cast<std::uint32_t>(piece_index)});
  }

  for (auto file : files_to_create) {
    file->stream.open(file->info.path, mode | std::ios::trunc);
    file->stream.seekp(file->info.length - 1, std::ios::beg);
    file->stream.write("", 1);
    file->stream.flush();

    if (file->stream.bad()) {
      Error(std::format("Creating file {} failed", file->info.path.string()));
      return false;
    }
  }

  return !stop_token.stop_requested();
}

} // namespace tortoise