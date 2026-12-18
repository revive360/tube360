#pragma once
#include "common.hpp"
namespace updates {
// Envelope das regras v2 (rules.v2.bin) e do cache local: "T3R2" | nonce[24] | mac[16] | ciphertext, XChaCha20-Poly1305
// (monocypher crypto_aead_lock) com os 4 bytes do magic como dado associado.
// rules.v2.bin: o texto claro é u32 big-endian n | rules.json (n bytes) | rules.json.sig (o resto).
// Decifrar só abre o pacote: assinatura Ed25519, schema e versão seguem em RuleStore::accept.
constexpr size_t rulesEnvelopeMax = maxDocument + 512;
// Chave de 32 bytes em 64 dígitos hexadecimais.
bool parseRulesKey(const string& hex, unsigned char key[32]);
bool openRules(const string& blob, const unsigned char key[32], string& bytes, string& signature);
// Envelope genérico (cache de regras e regras embutidas). O nonce é derivado do texto claro e da chave (SHA-256), sem gerador aleatório.
string sealBytes(const string& plain, const unsigned char key[32]);
bool openBytes(const string& blob, const unsigned char key[32], string& plain, size_t maxBlob);
// Chave do build oficial (false sem TUBE360_RULES_KEY_HEX); definida pela biblioteca tube360-rules-key, que a guarda embaralhada.
bool buildRulesKey(unsigned char key[32]);
}
