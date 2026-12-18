#include "rules_envelope.hpp"
#include "monocypher.h"
#include <mbedtls/sha256.h>
#include <cstring>

namespace updates {
namespace {
constexpr char magic[4]={'T','3','R','2'};
constexpr size_t headerSize=sizeof(magic)+24+16;
}
bool parseRulesKey(const string& hex,unsigned char key[32]) {
    if (hex.size()!=64) return false;
    unsigned char out[32];
    for (size_t i=0;i<32;i++) {
        int v[2];
        for (int j=0;j<2;j++) {
            char c=hex[i*2+j];
            v[j]=c>='0'&&c<='9' ? c-'0' : c>='a'&&c<='f' ? c-'a'+10 : c>='A'&&c<='F' ? c-'A'+10 : -1;
            if (v[j]<0) return false;
        }
        out[i]=static_cast<unsigned char>(v[0]<<4|v[1]);
    }
    std::memcpy(key,out,32);
    return true;
}
bool openBytes(const string& blob,const unsigned char key[32],string& plain,size_t maxBlob) {
    plain.clear();
    if (blob.size()<=headerSize || blob.size()>maxBlob || std::memcmp(blob.data(),magic,sizeof(magic))!=0) return false;
    const auto* p=reinterpret_cast<const uint8_t*>(blob.data());
    size_t n=blob.size()-headerSize;
    string out(n,'\0');
    if (crypto_aead_unlock(reinterpret_cast<uint8_t*>(&out[0]),p+sizeof(magic)+24,key,p+sizeof(magic),
            reinterpret_cast<const uint8_t*>(magic),sizeof(magic),p+headerSize,n)!=0) return false;
    plain=std::move(out);
    return true;
}
string sealBytes(const string& plain,const unsigned char key[32]) {
    string seed(reinterpret_cast<const char*>(key),32); seed+=plain;
    unsigned char h[32];
    if (mbedtls_sha256(reinterpret_cast<const unsigned char*>(seed.data()),seed.size(),h,0)!=0) return {};
    string out(headerSize+plain.size(),'\0');
    auto* p=reinterpret_cast<uint8_t*>(&out[0]);
    std::memcpy(p,magic,sizeof(magic)); std::memcpy(p+sizeof(magic),h,24);
    crypto_aead_lock(p+headerSize,p+sizeof(magic)+24,key,p+sizeof(magic),reinterpret_cast<const uint8_t*>(magic),sizeof(magic),
        reinterpret_cast<const uint8_t*>(plain.data()),plain.size());
    return out;
}
bool openRules(const string& blob,const unsigned char key[32],string& bytes,string& signature) {
    bytes.clear(); signature.clear();
    string plain;
    if (!openBytes(blob,key,plain,rulesEnvelopeMax) || plain.size()<4) return false;
    size_t n=plain.size();
    size_t rules=size_t(uint8_t(plain[0]))<<24|size_t(uint8_t(plain[1]))<<16|size_t(uint8_t(plain[2]))<<8|uint8_t(plain[3]);
    if (rules==0 || rules>maxDocument || rules>n-4 || n-4-rules>129) return false;
    bytes=plain.substr(4,rules); signature=plain.substr(4+rules);
    return true;
}
}
