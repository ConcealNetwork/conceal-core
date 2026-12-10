// Copyright (c) 2012-2017 The Cryptonote developers
// Copyright (c) 2018-2023 Conceal Network & Conceal Devs
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include <cstring>

#include "gtest/gtest.h"

#include "crypto/crypto.h"

namespace {

const crypto::KeyImage I = {{0x01, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00}};
const crypto::KeyImage L = {{0xed, 0xd3, 0xf5, 0x5c, 0x1a, 0x63, 0x12, 0x58, 0xd6, 0x9c, 0xf7,
                              0xa2, 0xde, 0xf9, 0xde, 0x14, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00,
                              0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x00, 0x10}};

void expectSame(const crypto::KeyImage &left, const crypto::KeyImage &right) {
  EXPECT_EQ(0, std::memcmp(&left, &right, sizeof(crypto::KeyImage)));
}

crypto::KeyImage scalarOne() {
  crypto::KeyImage one{};
  one.data[0] = 1;
  return one;
}

crypto::PublicKey publicFromScalarOne() {
  crypto::SecretKey secret{};
  secret.data[0] = 1;
  crypto::PublicKey pub{};
  EXPECT_TRUE(crypto::secret_key_to_public_key(secret, pub));
  return pub;
}

crypto::KeyImage asKeyImage(const crypto::PublicKey &pub) {
  crypto::KeyImage image{};
  std::memcpy(&image, &pub, sizeof(image));
  return image;
}

} // namespace

TEST(ScalarmultKey, nonCanonicalEncodingReturnsZero) {
  crypto::KeyImage point{};
  std::memset(point.data, 0xff, sizeof(point.data));
  const crypto::KeyImage byOne = crypto::scalarmultKey(point, scalarOne());
  const crypto::KeyImage byOrder = crypto::scalarmultKey(point, L);
  expectSame(crypto::KeyImage(), byOne);
  expectSame(crypto::KeyImage(), byOrder);
  EXPECT_NE(0, std::memcmp(&I, &byOrder, sizeof(I)));
}

TEST(ScalarmultKey, negativeZeroXReturnsZero) {
  crypto::KeyImage point{};
  point.data[0] = 0x01;
  point.data[31] = 0x80;
  const crypto::KeyImage byOne = crypto::scalarmultKey(point, scalarOne());
  const crypto::KeyImage byOrder = crypto::scalarmultKey(point, L);
  expectSame(crypto::KeyImage(), byOne);
  expectSame(crypto::KeyImage(), byOrder);
  EXPECT_NE(0, std::memcmp(&I, &byOrder, sizeof(I)));
}

TEST(ScalarmultKey, multiplyByOneKeepsPoint) {
  const crypto::KeyImage point = asKeyImage(publicFromScalarOne());
  expectSame(point, crypto::scalarmultKey(point, scalarOne()));
}

TEST(ScalarmultKey, primeSubgroupImageMapsToIdentity) {
  const crypto::PublicKey pub = publicFromScalarOne();
  crypto::SecretKey secret{};
  secret.data[0] = 1;
  crypto::KeyImage image{};
  crypto::generate_key_image(pub, secret, image);
  expectSame(I, crypto::scalarmultKey(image, L));
}
