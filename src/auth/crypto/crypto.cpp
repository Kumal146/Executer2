#include "crypto.h"

#include <cryptoheader/sha.h>
#include <cryptoheader/hex.h>
#include <cryptoheader/aes.h>
#include <cryptoheader/modes.h>
#include <cryptoheader/base64.h>
#include <cryptoheader/md5.h>
#include <cryptoheader/crc.h>
#include <cryptoheader/rsa.h>
#include <cryptoheader/osrng.h>

#include "../../misc/xor/xor.h"
inline constexpr char to_lower(const char c)
{
    return (c >= 'A' && c <= 'Z') ? (c - 'A' + 'a') : c;
}

auto crypto::hash(const char* str) -> __int32
{
    uint32_t hash = 0;

    for (; *str; ++str)
    {
        hash += to_lower(*str);
        hash += (hash << 10);
        hash ^= (hash >> 6);
    }

    hash += (hash << 3);
    hash ^= (hash >> 11);
    hash += (hash << 15);

    return hash;
}

float inverse_square(float x)
{
    float xhalf = 0.5f * x;
    int i = *(int*)&x;            // store floating-point bits in integer
    i = 0x5f3759df - (i >> 1);    // initial guess for Newton's method
    x = *(float*)&i;              // convert new bits into float
    x = x * (1.5f - xhalf * x * x);     // One round of Newton's method
    return x;
}

auto crypto::rand_secure() -> unsigned int
{
    static unsigned int seed = __rdtsc();

    seed = seed * 1103515245 + round(inverse_square(34985 * __rdtsc()) / 2);

    return (unsigned int)(seed / 65536) % 32768;
}

auto crypto::random_string(int length) -> std::string
{
    std::string dictionary = _("0123456789ABCDEFGHIJKLMNOPQRSTUVWXYZabcdefghijklmnopqrstuvwxyz");
    std::string buff = "";

    for (int i = 0; i < length; i++)
        buff += dictionary.at(rand_secure() % dictionary.length());

    return buff;
}

auto crypto::base64encode(std::string str) -> std::string
{
    std::string decoded;

    CryptoPP::StringSource ss(str, true,
        new CryptoPP::Base64Encoder(
            new CryptoPP::StringSink(decoded), false
        ));

    return decoded;
}

auto crypto::base64decode(std::string str) -> std::string
{
    std::string decoded;

    CryptoPP::StringSource ss(str, true,
        new CryptoPP::Base64Decoder(
            new CryptoPP::StringSink(decoded)
        ));

    return decoded;
}

auto crypto::aes256encrypt(std::string str, std::string key, std::string iv) -> std::string
{
    std::string output;

    CryptoPP::CBC_Mode<CryptoPP::AES>::Encryption encryption((uint8_t*)key.data(), key.size(), (uint8_t*)iv.data());
    CryptoPP::StringSource encryptor(str, true,
        new CryptoPP::StreamTransformationFilter(encryption,
            new CryptoPP::Base64Encoder(
                new CryptoPP::StringSink(output),
                false
            )
        )
    );

    return output;
}

auto crypto::aes256decrypt(std::string str, std::string key, std::string iv) -> std::string
{
    std::string output;

    try {
        CryptoPP::CBC_Mode<CryptoPP::AES>::Decryption decryption((uint8_t*)key.data(), key.size(), (uint8_t*)iv.data());

        CryptoPP::StringSource decryptor(str, true,
            new CryptoPP::Base64Decoder(
                new CryptoPP::StreamTransformationFilter(decryption, new CryptoPP::StringSink(output), CryptoPP::BlockPaddingSchemeDef::PKCS_PADDING)
            )
        );
    }
    catch (const CryptoPP::Exception)
    {
        output = "";
    }

    return output;
}

auto crypto::sha256hash(char* data, size_t size) -> std::string
{
    uint8_t digest[CryptoPP::SHA256::DIGESTSIZE];

    CryptoPP::SHA256().CalculateDigest(digest, (uint8_t*)data, size);

    std::string str;

    str.resize(CryptoPP::SHA256::DIGESTSIZE);

    memcpy(&str.at(0), digest, strlen((char*)digest));

    return base64encode(str);
}

auto crypto::md5hash(char* data, size_t size) -> std::string
{
    uint8_t digest[CryptoPP::MD5::DIGESTSIZE];

    CryptoPP::MD5 hash;

    hash.CalculateDigest(digest, (const uint8_t*)data, size);

    CryptoPP::HexEncoder encoder;
    std::string output;

    encoder.Attach(new CryptoPP::StringSink(output));
    encoder.Put(digest, sizeof(digest));
    encoder.MessageEnd();

    return output;
}

auto crypto::cr32chash(char* data, size_t size) -> std::string
{
    CryptoPP::CRC32 crc;
    uint8_t digest[CryptoPP::CRC32::DIGESTSIZE];

    crc.Update((const uint8_t*)data, size);
    crc.Final(digest);

    CryptoPP::HexEncoder encoder;
    std::string output;

    encoder.Attach(new CryptoPP::StringSink(output));
    encoder.Put(digest, crc.DigestSize());
    encoder.MessageEnd();

    return output;
}

auto crypto::rsaencrypt(std::string str, std::string n_str, std::string e_str) -> std::string
{
    CryptoPP::AutoSeededRandomPool rng;

    CryptoPP::Integer n(n_str.c_str()), e(e_str.c_str());

    CryptoPP::RSA::PublicKey public_key;

    public_key.Initialize(n, e);

    CryptoPP::RSAES_OAEP_SHA_Encryptor encryptor(public_key);

    std::string cipher;

    try {

        CryptoPP::StringSource ss1(str, true, new CryptoPP::PK_EncryptorFilter(rng, encryptor, new CryptoPP::StringSink(cipher)));
    }
    catch (const CryptoPP::Exception& e) {
    }

    return cipher;
}

auto crypto::rsadecrypt(std::string str, std::string n_str, std::string e_str, std::string d_str) -> std::string
{
    CryptoPP::AutoSeededRandomPool rng;

    CryptoPP::Integer n(n_str.c_str()), e(e_str.c_str()), d(d_str.c_str());

    CryptoPP::RSA::PrivateKey private_key;

    private_key.Initialize(n, e, d);

    CryptoPP::RSAES_OAEP_SHA_Decryptor encryptor(private_key);

    std::string cipher;

    cipher.reserve(encryptor.FixedCiphertextLength());

    if (str.length() != 1152)
        str.resize(1152);

    try {
        CryptoPP::StringSource ss1(str, true, new CryptoPP::PK_DecryptorFilter(rng, encryptor, new CryptoPP::StringSink(cipher)));
    }
    catch (const CryptoPP::Exception& e) {
    }

    return cipher;
}