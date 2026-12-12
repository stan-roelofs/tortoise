#ifndef TORTOISE_EVENT_HPP
#define TORTOISE_EVENT_HPP

#include <functional>
#include <utility>

#include <tortoise/peer_info.hpp>
#include <tortoise/torrent.hpp>

namespace tortoise {
namespace event {
struct Event {
  enum Type {
    TorrentError = (1 << 0),
    TorrentStatusChanged = (1 << 1),
    PeerStatusChanged = (1 << 2),
    PieceAcquired = (1 << 3),
    Last = (1 << 4)
  };

  explicit Event(TorrentHandle handle, Type type) : handle(std::move(handle)), type(type) {}
  virtual ~Event() = default;
  TorrentHandle handle;
  Type type;
};

struct TorrentError : Event {
  enum class Code { FileError };

  TorrentError(TorrentHandle handle, Code code) : Event(std::move(handle), Type::TorrentError), code(code) {}
  Code code;
};

struct TorrentStatusChanged : Event {
  TorrentStatusChanged(TorrentHandle handle, TorrentState status)
      : Event(std::move(handle), Type::TorrentStatusChanged), status(status) {}
  TorrentState status;
};

struct PeerStatusChanged : Event {
  PeerStatusChanged(TorrentHandle handle, PeerInfo info, PeerStatus status)
      : Event(std::move(handle), Type::PeerStatusChanged), info(std::move(info)), status(status) {}
  PeerInfo info;
  PeerStatus status;
};

struct PieceAcquired : Event {
  PieceAcquired(TorrentHandle handle, std::uint32_t piece_index)
      : Event(std::move(handle), Type::PieceAcquired), piece_index(piece_index) {}
  std::uint32_t piece_index;
};

struct Callbacks {
  std::function<void(TorrentStatusChanged)> torrent_status_changed;
  std::function<void(TorrentError)> torrent_error;
  std::function<void(PeerStatusChanged)> peer_status_changed;
  std::function<void(PieceAcquired)> piece_acquired;
};
} // namespace event

} // namespace tortoise

#endif