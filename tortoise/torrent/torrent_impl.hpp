#ifndef TORTOISE_TORRENT_IMPL_HPP
#define TORTOISE_TORRENT_IMPL_HPP

#include <chrono>
#include <list>
#include <thread>

#include <tortoise/event.hpp>
#include <tortoise/peer_info.hpp>
#include <tortoise/torrent.hpp>

#include "messages.hpp"
#include "peer.hpp"
#include "piece_manager.hpp"
#include "../session_messages.hpp"

namespace tortoise {
class Torrent : public std::enable_shared_from_this<Torrent>, torrent::MessageListener {
public:
  class PeerInfoProvider {
  public:
    virtual ~PeerInfoProvider() = default;
    virtual void RegisterTorrent(const Torrent &torrent, std::function<void(const std::vector<PeerInfo> &)> callback) = 0;
    virtual void UnregisterTorrent(const Torrent &torrent) = 0;
    virtual void RequestPeers(const Torrent &torrent, unsigned desired) = 0;
  };

  Torrent(TorrentParameters params, PeerInfoProvider &peer_info_provider, session::MessageQueue &session_message_queue);
  ~Torrent();

  bool RequestStart();
  void RequestStop(bool wait);

  std::shared_ptr<const Metainfo> GetMetainfo() const;
  PeerId GetPeerId() const;
  Statistics GetStatistics() const;
  TorrentState GetState() const;

private:
  // Override from MessageListener
  void OnHavePiece(std::uint32_t piece_index) override;
  void OnFilesPrepared() override;

  void OnNewPeers(const std::vector<PeerInfo> &new_peers);

  void RequestPeers();
  void UpdateStatistics();

  void Run(std::stop_token token);
  void ProcessPeers();
  void SetState(TorrentState status);

  session::MessageQueue &session_message_queue_;
  const std::shared_ptr<const TorrentParameters> parameters_;
  const std::shared_ptr<const Metainfo> metainfo_;
  const PeerId peer_id_;

  torrent::MessageQueue message_queue_;
  PieceManager piece_manager_;

  mutable std::recursive_mutex peer_mutex_;
  PeerInfoProvider &peer_info_provider_;
  std::chrono::steady_clock::time_point last_peer_request_;
  std::list<PeerInfo> potential_peers_;
  std::list<std::pair<std::unique_ptr<Peer>, PeerStatus>> peers_;

  mutable std::recursive_mutex data_mutex_;
  Statistics statistics_;
  TorrentState state_;
  std::jthread thread_;
};
} // namespace tortoise

#endif