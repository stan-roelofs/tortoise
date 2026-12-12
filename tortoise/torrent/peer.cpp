#include "peer.hpp"

#include <cassert>

#include <tortoise/exception.hpp>

#include "../util/log.hpp"

namespace {
const std::string_view log_tag = "Peer";

tortoise::PeerStatus ConnectionStatusToPeerStatus(tortoise::PeerConnection::Status status) {
  switch (status) {
  case tortoise::PeerConnection::Status::Connecting:
  case tortoise::PeerConnection::Status::Handshaking:
    return tortoise::PeerStatus::Connecting;
  case tortoise::PeerConnection::Status::Connected:
    return tortoise::PeerStatus::Connected;
  case tortoise::PeerConnection::Status::Finished:
    return tortoise::PeerStatus::Disconnected;
  }

  throw tortoise::Exception("Invalid status");
}
} // namespace

namespace tortoise {
Peer::Peer(torrent::MessageQueue &message_queue, PeerInfo peer_info, std::shared_ptr<const TorrentParameters> torrent_parameters,
           std::shared_ptr<const Metainfo> metainfo, PeerId peer_id, PieceManager &piece_manager)
    : message_queue_(message_queue), torrent_parameters_(std::move(torrent_parameters)), metainfo_(std::move(metainfo)),
      peer_info_(peer_info),
      connection_(peer_info, torrent_parameters_, metainfo_, peer_id,
                  PeerConnection::MessageCallbacks(
                      std::bind(&Peer::OnMessageChoke, this), std::bind(&Peer::OnMessageUnchoke, this),
                      std::bind(&Peer::OnMessageInterested, this), std::bind(&Peer::OnMessageNotInterested, this),
                      std::bind(&Peer::OnMessageHave, this, std::placeholders::_1),
                      std::bind(&Peer::OnMessageBitfield, this, std::placeholders::_1),
                      std::bind(&Peer::OnMessageRequest, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3),
                      std::bind(&Peer::OnMessagePiece, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3),
                      std::bind(&Peer::OnMessageCancel, this, std::placeholders::_1, std::placeholders::_2, std::placeholders::_3),
                      std::bind(&Peer::OnMessagePort, this, std::placeholders::_1))),
      connection_status_(PeerConnection::Status::Connecting), status_(PeerStatus::Connecting), am_choking_(true), am_interested_(false),
      peer_choking_(true), peer_interested_(false), piece_manager_(piece_manager), handle_(PieceManager::INVALID_HANDLE) {
  if (!torrent_parameters_ || !metainfo_)
    throw InvalidArgumentException("Invalid pointer");

  message_queue_.AddListener(this, torrent::Message::Type::HavePiece);
  handle_ = piece_manager_.RegisterPeer();
}

Peer::~Peer() {
  piece_manager_.UnregisterPeer(handle_);
  message_queue_.RemoveListener(this);
}

const PeerInfo &Peer::GetPeerInfo() const { return peer_info_; }

PeerStatus Peer::GetStatus() const { return status_; }

std::uint64_t Peer::GetDownloadSpeed() const {
  if (connection_status_ != PeerConnection::Status::Connected)
    return 0;
  return connection_.GetDownloadSpeed();
}

std::uint64_t Peer::GetUploadSpeed() const {
  if (connection_status_ != PeerConnection::Status::Connected)
    return 0;
  return connection_.GetUploadSpeed();
}

PeerStatus Peer::Process() {
  const auto status = connection_.Process();
  if (connection_status_ != status) {
    if (status == PeerConnection::Status::Connected) {
      assert(connection_status_ == PeerConnection::Status::Connecting || connection_status_ == PeerConnection::Status::Handshaking);
      connection_.SendBitfield(piece_manager_.GetBitfield());
    }
    status_ = ConnectionStatusToPeerStatus(status);
    connection_status_ = status;
  }

  if (connection_status_ != tortoise::PeerConnection::Status::Connected)
    return status_;

  UpdateInterested();

  if (peer_choking_ || requested_blocks_.size() >= torrent_parameters_->peer.request_queue_size)
    return status_;

  MakeRequests();

  return status_;
}

void Peer::UpdateInterested() {
  bool interested = false;
  if (!requested_blocks_.empty() || !request_queue_.empty())
    interested = true;
  else
    interested = piece_manager_.HaveInterestingPiece(handle_);

  if (am_interested_ != interested) {
    am_interested_ = interested;
    if (am_interested_)
      connection_.SendInterested();
    else
      connection_.SendNotInterested();
  }
}

void Peer::MakeRequests() {
  const unsigned desired_requests = torrent_parameters_->peer.request_queue_size;
  if (requested_blocks_.size() >= desired_requests)
    return;

  const auto requests_to_send = desired_requests - requested_blocks_.size();
  while (request_queue_.size() < requests_to_send) {
    const auto blocks = piece_manager_.GetRequests(handle_);
    if (blocks.empty())
      break;
    for (const auto &block : blocks)
      request_queue_.push(block);
  }

  while (!request_queue_.empty() && requested_blocks_.size() < desired_requests) {
    const auto block = request_queue_.front();
    request_queue_.pop();

    if (piece_manager_.HavePiece(block.piece_index))
      continue;

    requested_blocks_.insert(block);
    connection_.SendRequest(block.piece_index, block.offset, block.length);
  }
}

void Peer::OnHavePiece(std::uint32_t piece_index) {
  if (connection_status_ != PeerConnection::Status::Connected)
    return;
  connection_.SendHave(piece_index);

  for (auto it = requested_blocks_.begin(); it != requested_blocks_.end();) {
    if (it->piece_index == piece_index) {
      connection_.SendCancel(it->piece_index, it->offset, it->length);
      it = requested_blocks_.erase(it);
    } else
      ++it;
  }
}

void Peer::OnMessage(const torrent::Message &message) {
  assert(message.type == torrent::Message::Type::HavePiece);
  OnHavePiece(static_cast<const torrent::HavePiece &>(message).piece_index);
}

void Peer::OnMessageChoke() {
  LOG_INFO(log_tag, std::format("Peer {} choked us", peer_info_.ToString()));
  peer_choking_ = true;
}

void Peer::OnMessageUnchoke() {
  LOG_INFO(log_tag, std::format("Peer {} unchoked us", peer_info_.ToString()));
  peer_choking_ = false;
}

void Peer::OnMessageInterested() {
  LOG_INFO(log_tag, std::format("Peer {} is interested", peer_info_.ToString()));
  peer_interested_ = true;
}

void Peer::OnMessageNotInterested() {
  LOG_INFO(log_tag, std::format("Peer {} is not interested", peer_info_.ToString()));
  peer_interested_ = false;
}

void Peer::OnMessageHave(std::uint32_t piece_index) {
  LOG_INFO(log_tag, std::format("Peer {} has piece {}", peer_info_.ToString(), piece_index));

  piece_manager_.SetPeerHave(handle_, piece_index);
}

void Peer::OnMessageBitfield(ByteVector bitfield) {
  LOG_INFO(log_tag, std::format("Peer {} sent bitfield", peer_info_.ToString()));

  piece_manager_.SetPeerBitfield(handle_, bitfield);
}

void Peer::OnMessageRequest(std::uint32_t index, std::uint32_t begin, std::uint32_t length) {
  LOG_INFO(log_tag, std::format("Peer {} requested block {}, begin {}, length {}", peer_info_.ToString(), index, begin, length));

  // TODO: only allow 2^14 or 2^15 block sizes, unless this is the last block in which case it can be smaller
}

void Peer::OnMessagePiece(std::uint32_t index, std::uint32_t begin, ByteVector piece) {
  const auto it = requested_blocks_.find(Block{index, begin, static_cast<std::uint32_t>(piece.size())});
  if (it == requested_blocks_.end() || it->length != static_cast<std::uint32_t>(piece.size())) {
    LOG_WARN(log_tag, std::format("Peer {} sent invalid block or we no longer need it {}, begin {}, length {}", peer_info_.ToString(),
                                  index, begin, piece.size()));
    return;
  }

  LOG_DEBUG(log_tag, std::format("Peer {} sent block {}, begin {}, length {}", peer_info_.ToString(), index, begin, piece.size()));
  requested_blocks_.erase(Block{index, begin, 0});
  piece_manager_.ReceiveBlock(handle_, index, begin, std::move(piece));
}

void Peer::OnMessageCancel(std::uint32_t index, std::uint32_t begin, std::uint32_t length) {
  LOG_INFO(log_tag, std::format("Peer {} cancelled request {}, begin {}, length {}", peer_info_.ToString(), index, begin, length));
}

void Peer::OnMessagePort(std::uint16_t port) { LOG_INFO(log_tag, std::format("Peer {} sent port {}", peer_info_.ToString(), port)); }
} // namespace tortoise