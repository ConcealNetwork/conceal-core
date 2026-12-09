// Copyright (c) 2019 The Circle Foundation
// Copyright (c) 2019 fireice-uk
// Distributed under the MIT/X11 software license, see the accompanying
// file COPYING or http://www.opensource.org/licenses/mit-license.php.

#include "pow_hash/cn_slow_hash.hpp"
#include "cryptonight.hpp"

namespace crypto {

namespace {

template <cryptonight_algo ALGO>
void runCryptonightHash(cn_context &context, const void *data, size_t length, Hash &hash) {
#if defined(ARM)
	// cryptonight.hpp / cn_aux.hpp compile out the hardware AES step when ARM is
	// defined, so ARM must always use the software AES instantiation.
	cryptonight_hash<true, ALGO>(data, length, reinterpret_cast<char *>(&hash), context);
#else
	if(hw_check_aes())
		cryptonight_hash<false, ALGO>(data, length, reinterpret_cast<char *>(&hash), context);
	else
		cryptonight_hash<true, ALGO>(data, length, reinterpret_cast<char *>(&hash), context);
#endif
}

} // namespace

void cn_slow_hash_v0(cn_context &context, const void *data, size_t length, Hash &hash) {
	runCryptonightHash<CRYPTONIGHT>(context, data, length, hash);
}

void cn_fast_slow_hash_v1(cn_context &context, const void *data, size_t length, Hash &hash) {
	runCryptonightHash<CRYPTONIGHT_FAST_V8>(context, data, length, hash);
}

void cn_conceal_slow_hash_v0(cn_context &context, const void *data, size_t length, Hash &hash) {
	runCryptonightHash<CRYPTONIGHT_CONCEAL>(context, data, length, hash);
}

void cn_gpu_hash_v0(cn_context &context, const void *data, size_t length, Hash &hash) {
    context.cn_gpu_state.hash(data, length, reinterpret_cast<char *>(&hash));
}
}
