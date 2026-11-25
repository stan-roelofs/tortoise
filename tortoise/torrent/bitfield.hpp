#ifndef TORTOISE_TORRENT_BITFIELD_HPP
#define TORTOISE_TORRENT_BITFIELD_HPP

#include <mutex>

#include "../util/util.hpp"

namespace tortoise {
class Bitfield {
public:
  Bitfield(std::size_t nr_pieces);

  bool HasPiece(std::uint32_t index) const;
  void SetHavePiece(std::uint32_t index);

  void FromBytes(ByteVector bytes);
  ByteVector AsBytes() const;
  std::size_t SizeInBytes() const;
  std::size_t Size() const;
  bool Complete() const;

private:
  mutable std::mutex mutex_;
  const std::size_t nr_pieces_;
  std::size_t have_pieces_;
  ByteVector bitfield_;
};
} // namespace tortoise

#endif