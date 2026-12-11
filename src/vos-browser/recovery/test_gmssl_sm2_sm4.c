#include <gmssl/sm2.h>
#include <gmssl/sm4.h>
#include <stdio.h>
#include <string.h>

int main(void) {
    SM4_KEY enc, dec;
    uint8_t raw_key[16] = {0}, iv[16] = {0};
    uint8_t data[32] = {1, 2, 3}, ciphertext[48], output[48];
    size_t encrypted = 0, decrypted = 0;
    sm4_set_encrypt_key(&enc, raw_key);
    sm4_set_decrypt_key(&dec, raw_key);
    if (sm4_cbc_padding_encrypt(&enc, iv, data, sizeof(data), ciphertext, &encrypted) != 1 ||
        sm4_cbc_padding_decrypt(&dec, iv, ciphertext, encrypted, output, &decrypted) != 1 ||
        decrypted != sizeof(data) || memcmp(data, output, decrypted))
        return 1;

    uint8_t invalid[32] = {0}, untouched[48] = {0};
    invalid[31] = 2;
    sm4_cbc_encrypt(&enc, iv, invalid, 2, ciphertext);
    memset(output, 0, sizeof(output));
    decrypted = 99;
    if (sm4_cbc_padding_decrypt(&dec, iv, ciphertext, 32, output, &decrypted) != -1 ||
        decrypted != 99 || memcmp(output, untouched, sizeof(output)))
        return 2;

    SM2_KEY private_key, public_key;
    SM2_SIGN_CTX ctx;
    uint8_t sig[SM2_MAX_SIGNATURE_SIZE];
    size_t siglen = 0;
    if (sm2_key_generate(&private_key) != 1 ||
        sm2_key_set_public_key(&public_key, &private_key.public_key) != 1 ||
        sm2_sign_init(&ctx, &private_key, SM2_DEFAULT_ID, SM2_DEFAULT_ID_LENGTH) != 1 ||
        sm2_sign_update(&ctx, data, sizeof(data)) != 1 ||
        sm2_sign_finish(&ctx, sig, &siglen) != 1 ||
        sm2_verify_init(&ctx, &public_key, SM2_DEFAULT_ID, SM2_DEFAULT_ID_LENGTH) != 1 ||
        sm2_verify_update(&ctx, data, sizeof(data)) != 1 ||
        sm2_verify_finish(&ctx, sig, siglen) != 1)
        return 3;
    data[0] ^= 1;
    if (sm2_verify_init(&ctx, &public_key, SM2_DEFAULT_ID, SM2_DEFAULT_ID_LENGTH) != 1 ||
        sm2_verify_update(&ctx, data, sizeof(data)) != 1 ||
        sm2_verify_finish(&ctx, sig, siglen) == 1)
        return 4;
    puts("SM4-CBC round trip and padding rejection; SM2 verification and message rejection");
    return 0;
}
