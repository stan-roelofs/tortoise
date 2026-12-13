#include <gtest/gtest.h>

#include <tortoise/exception.hpp>

#include "torrent/bitfield.hpp"

using namespace tortoise;

TEST(Bitfield, TracksPiecesAndUsesNetworkBitOrder) {
  Bitfield bitfield(10);

  EXPECT_EQ(bitfield.Size(), 10);
  EXPECT_EQ(bitfield.SizeInBytes(), 2);
  EXPECT_FALSE(bitfield.Complete());

  bitfield.SetHavePiece(0);
  bitfield.SetHavePiece(0);
  bitfield.SetHavePiece(7);
  bitfield.SetHavePiece(8);
  bitfield.SetHavePiece(9);

  EXPECT_EQ(bitfield.AsBytes(), (ByteVector{0x81, 0xC0}));
  EXPECT_FALSE(bitfield.Complete());

  for (std::uint32_t index = 1; index < 7; ++index)
    bitfield.SetHavePiece(index);

  EXPECT_TRUE(bitfield.Complete());
}

TEST(Bitfield, FromBytesRecountsPiecesAndIgnoresPaddingBits) {
  Bitfield bitfield(3);

  bitfield.FromBytes({0xFF});
  EXPECT_TRUE(bitfield.Complete());
  EXPECT_TRUE(bitfield.HasPiece(0));
  EXPECT_TRUE(bitfield.HasPiece(1));
  EXPECT_TRUE(bitfield.HasPiece(2));

  bitfield.FromBytes({0x80});
  EXPECT_FALSE(bitfield.Complete());
  EXPECT_TRUE(bitfield.HasPiece(0));
  EXPECT_FALSE(bitfield.HasPiece(1));
  EXPECT_FALSE(bitfield.HasPiece(2));
}

TEST(Bitfield, RejectsOutOfRangeIndicesAndWrongByteCount) {
  Bitfield bitfield(8);

  EXPECT_THROW(bitfield.HasPiece(8), InvalidArgumentException);
  EXPECT_THROW(bitfield.SetHavePiece(8), InvalidArgumentException);
  EXPECT_THROW(bitfield.FromBytes({}), InvalidArgumentException);
  EXPECT_FALSE(bitfield.HasPiece(0));
}
