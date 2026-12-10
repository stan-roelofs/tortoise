#ifndef TORTOISE_TORRENT_BITFIELD_HPP
#define TORTOISE_TORRENT_BITFIELD_HPP

#include <mutex>

#include "../util/util.hpp"

namespace tortoise {
class Bitfield {
public:
  Bitfield(std::uint32_t nr_pieces);

  bool HasPiece(std::uint32_t index) const;
  void SetHavePiece(std::uint32_t index);

  void FromBytes(ByteVector bytes);
  ByteVector AsBytes() const;
  std::uint32_t SizeInBytes() const;
  std::uint32_t Size() const;
  bool Complete() const;

private:
  mutable std::mutex mutex_;
  const std::uint32_t nr_pieces_;
  std::uint32_t have_pieces_;
  ByteVector bitfield_;
};
} // namespace tortoise

#endif