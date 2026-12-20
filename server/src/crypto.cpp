#include "crypto.h"

#include <openssl/crypto.h>
#include <openssl/evp.h>
#include <openssl/rand.h>

#include <stdexcept>

namespace {
std::string toHex(const unsigned char* data, size_t len) {
  static const char* digits = "0123456789abcdef";
  std::string out;
  out.reserve(len * 2);
  for (size_t i = 0; i < len; ++i) {
    out.push_back(digits[data[i] >> 4]);
    out.push_back(digits[data[i] & 0xF]);
  }
  return out;
}
}  // namespace

std::string generateSalt() {
  unsigned char buf[16];
  if (RAND_bytes(buf, sizeof(buf)) != 1) throw std::runtime_error("RAND_bytes falhou");
  return toHex(buf, sizeof(buf));
}

std::string hashPassword(const std::string& password, const std::string& salt) {
  unsigned char out[32];
  PKCS5_PBKDF2_HMAC(password.data(), static_cast<int>(password.size()),
                    reinterpret_cast<const unsigned char*>(salt.data()), static_cast<int>(salt.size()),
                    100000, EVP_sha256(), sizeof(out), out);
  return toHex(out, sizeof(out));
}

bool safeEquals(const std::string& a, const std::string& b) {
  return a.size() == b.size() && CRYPTO_memcmp(a.data(), b.data(), a.size()) == 0;
}
