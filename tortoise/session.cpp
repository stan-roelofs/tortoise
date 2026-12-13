#include <tortoise/session.hpp>

#include <algorithm>
#include <filesystem>

#include "torrent/torrent_impl.hpp"
#include "tortoise/event.hpp"
#include "tracker/manager.hpp"

namespace tortoise {
class Session::Implementation : public EventQueue::Listener {
public:
  Implementation(event::Callbacks callbacks) : callbacks_(std::move(callbacks)) {
    EventQueue::TypeMask message_types = 0;
    if (callbacks_.torrent_error)
      message_types |= event::Event::Type::TorrentError;
    if (callbacks_.torrent_status_changed)
      message_types |= event::Event::Type::TorrentStatusChanged;
    if (callbacks_.peer_status_changed)
      message_types |= event::Event::Type::PeerStatusChanged;
    if (callbacks_.piece_acquired)
      message_types |= event::Event::Type::PieceAcquired;
    event_queue_.AddListener(this, message_types);
  }

  ~Implementation() {
    std::scoped_lock lock(mutex_);
    for (auto &torrent : torrents_)
      torrent->RequestStop(true);
    torrents_.clear();
    event_queue_.RemoveListener(this);
  }

  TorrentHandle AddTorrent(TorrentParameters parameters) {
    if (parameters.save_path.empty())
      parameters.save_path = std::filesystem::current_path();

    // TODO check if torrent already exists
    auto torrent = std::make_shared<Torrent>(parameters, tracker_manager_, event_queue_);

    {
      std::scoped_lock lock(mutex_);
      torrents_.push_back(torrent);
    }

    return TorrentHandle{torrent};
  }

  void RemoveTorrent(TorrentHandle handle) {
    if (!handle.IsValid())
      return;

    std::scoped_lock lock(mutex_);
    auto it = std::find_if(torrents_.begin(), torrents_.end(), [handle](const auto &torrent) { return TorrentHandle(torrent) == handle; });
    if (it != torrents_.end())
      torrents_.erase(it);
  }

  void HandleEvents() {
    std::scoped_lock guard(mutex_);
    event_queue_.Process();
  }

  void OnMessage(const event::Event &event) override {
    switch (event.type) {
    case event::Event::Type::TorrentError:
      if (callbacks_.torrent_error)
        callbacks_.torrent_error(static_cast<const event::TorrentError &>(event));
      break;
    case event::Event::Type::TorrentStatusChanged:
      if (callbacks_.torrent_status_changed)
        callbacks_.torrent_status_changed(static_cast<const event::TorrentStatusChanged &>(event));
      break;
    case event::Event::Type::PeerStatusChanged:
      if (callbacks_.peer_status_changed)
        callbacks_.peer_status_changed(static_cast<const event::PeerStatusChanged &>(event));
      break;
    case event::Event::Type::PieceAcquired:
      if (callbacks_.piece_acquired)
        callbacks_.piece_acquired(static_cast<const event::PieceAcquired &>(event));
      break;
    case event::Event::Type::Last:
      break;
    }
  }

private:
  // Keep this before torrents_ so it is destroyed after
  tracker::Manager tracker_manager_;
  EventQueue event_queue_;

  std::vector<std::shared_ptr<Torrent>> torrents_;
  std::recursive_mutex mutex_;
  event::Callbacks callbacks_;
};

Session::Session(event::Callbacks callbacks) : implementation_(std::make_unique<Implementation>(callbacks)) {}

Session::~Session() = default;

TorrentHandle Session::AddTorrent(TorrentParameters params) { return implementation_->AddTorrent(params); }

void Session::RemoveTorrent(TorrentHandle handle) { implementation_->RemoveTorrent(handle); }

void Session::HandleEvents() { implementation_->HandleEvents(); }
} // namespace tortoise