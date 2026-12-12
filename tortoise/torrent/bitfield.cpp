#include "bitfield.hpp"

#include <mutex>
#include <tortoise/exception.hpp>

namespace tortoise {
Bitfield::Bitfield(std::uint32_t nr_pieces) : nr_pieces_(nr_pieces), have_pieces_(0) { bitfield_.resize((nr_pieces + 7) / 8, 0); }

inline std::uint32_t GetByteIndex(std::uint32_t index) { return index / 8; }
inline std::uint8_t GetBitMask(std::uint32_t index) { return 1 << (7 - (index % 8)); }

bool Bitfield::HasPiece(std::uint32_t index) const {
  if (index >= nr_pieces_)
    throw InvalidArgumentException("Invalid bitfield index");
  std::scoped_lock lock(mutex_);
  return (bitfield_[GetByteIndex(index)] & GetBitMask(index)) != 0;
}

void Bitfield::SetHavePiece(std::uint32_t index) {
  if (index >= nr_pieces_)
    throw InvalidArgumentException("Invalid bitfield index");
  std::scoped_lock lock(mutex_);
  const auto corrected_index = GetByteIndex(index);
  const uint8_t bitmask = GetBitMask(index);

  if ((bitfield_[corrected_index] & bitmask) == 0) {
    bitfield_[corrected_index] |= bitmask;
    ++have_pieces_;
  }
}

void Bitfield::FromBytes(ByteVector bytes) {
  if (bytes.size() != bitfield_.size())
    throw InvalidArgumentException("Invalid bitfield size");

  std::scoped_lock lock(mutex_);
  bitfield_ = std::move(bytes);
  have_pieces_ = 0;
  for (std::uint32_t i = 0; i < nr_pieces_; ++i) {
    if ((bitfield_[GetByteIndex(i)] & GetBitMask(i)) != 0)
      ++have_pieces_;
  }
}

ByteVector Bitfield::AsBytes() const {
  std::scoped_lock lock(mutex_);
  return bitfield_;
}
std::uint32_t Bitfield::SizeInBytes() const { return static_cast<std::uint32_t>(bitfield_.size()); }
std::uint32_t Bitfield::Size() const { return nr_pieces_; }

bool Bitfield::Complete() const {
  std::scoped_lock lock(mutex_);
  return have_pieces_ == nr_pieces_;
}
} // namespace tortoise