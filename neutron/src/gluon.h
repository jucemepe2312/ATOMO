#include <stdio.h>
#include <fcntl.h>
#include <unistd.h>
#include <string.h>
#include <openssl/evp.h>

static int hex_nibble(char c)
{
    if (c >= '0' && c <= '9')
    {
        return c - '0';
    }

    if (c >= 'a' && c <= 'f')
    {
        return c - 'a' + 10;
    }

    if (c >= 'A' && c <= 'F')
    {
        return c - 'A' + 10;
    }

    return -1;
}

int hex_to_bytes(const char* hex, unsigned char out[32])
{
    if (strlen(hex) != 64)
    {
        return -1;
    }

    for (int i = 0; i < 32; i++)
    {
        int high = hex_nibble(hex[2 * i]);
        int low = hex_nibble(hex[2 * i + 1]);
        if (high < 0 || low < 0)
        {
            return -1;
        }

        out[i] = (unsigned char) ((high << 4) | low);
    }

    return 0;
}

int sha256_file(const char* path, unsigned char out[32])
{
    int fd = open(path, O_RDONLY);
    if (fd < 0)
    {
        perror("open");
        return -1;
    }

    EVP_MD_CTX* contexto = EVP_MD_CTX_new();
    if (!contexto)
    {
        close(fd);
        return -1;
    }

    if (EVP_DigestInit_ex(contexto, EVP_sha256(), NULL) != 1)
    {
        EVP_MD_CTX_free(contexto);
        close(fd);
        return -1;
    }

    unsigned char buffer[65536];
    ssize_t n;
    while ((n = read(fd, buffer, sizeof(buffer))) > 0)
    {
        if (EVP_DigestUpdate(contexto, buffer, (size_t) n) != 1)
        {
            EVP_MD_CTX_free(contexto);
            close(fd);
            return -1;
        }
    }

    if (n < 0)
    {
        perror("read");
        EVP_MD_CTX_free(contexto);
        close(fd);
        return -1;
    }

    unsigned int len = 0;
    if (EVP_DigestFinal_ex(contexto, out, &len) != 1)
    {
        EVP_MD_CTX_free(contexto);
        close(fd);
        return -1;
    }

    EVP_MD_CTX_free(contexto);

    close(fd);
    return 0;
}
int sha256_file_limitado(const char* path, unsigned char out[32], size_t limite);
