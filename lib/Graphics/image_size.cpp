/*
 * Moondust, a free game engine for platform game making
 * Copyright (c) 2014-2027 Vitaly Novichkov <admin@wohlnet.ru>
 *
 * This software is licensed under a dual license system (MIT or GPL version 3 or later).
 * This means you are free to choose with which of both licenses (MIT or GPL version 3 or later)
 * you want to use this software.
 *
 * This program is distributed in the hope that it will be useful,
 * but WITHOUT ANY WARRANTY; without even the implied warranty of
 * MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.
 *
 * You can see text of MIT license in the LICENSE.mit file you can see in Engine folder,
 * or see https://mit-license.org/.
 *
 * You can see text of GPLv3 license in the LICENSE.gpl3 file you can see in Engine folder,
 * or see <http://www.gnu.org/licenses/>.
 */

#include "image_size.h"

#include <SDL2/SDL_rwops.h>
#include "sdl_proxy/sdl_stdinc.h"


#include <Utils/files.h>

static void parseComment(const std::string &comment, PGE_ImageInfo::ImageData *data)
{
    size_t begin = comment.find("PGE:");

    if(begin == std::string::npos)
        return; // No comment data!

    begin += 4;

    while(1)
    {
        size_t key_start = begin;
        size_t key_end = comment.find('=', key_start);

        if(key_end == std::string::npos)
            break;

        size_t value_start = key_end + 1;
        size_t value_end = comment.find(';', value_start);

        if(value_end == std::string::npos)
            break;

        std::string key = comment.substr(key_start, key_end - key_start);
        std::string value = comment.substr(value_start, value_end - value_start);

        if(key == "SCALE")
            data->scale_factor = SDL_atoi(value.c_str());

        begin = value_end + 1;
    };
}

static bool tryGIF(SDL_RWops* file, PGE_ImageInfo::ImageData *data)
{
    SDL_RWseek(file, 0, RW_SEEK_SET);
    const char *GIF1 = "GIF87a";
    const char *GIF2 = "GIF89a";
    char magic[6];
    std::string comment;

    if(SDL_RWread(file, magic, 1, 6) != 6)
        return false;

    bool found = false;

    if(SDL_strncmp(magic, GIF1, 6) == 0)
        found = true;

    if(SDL_strncmp(magic, GIF2, 6) == 0)
        found = true;

    if(!found)
        return false;

    unsigned char size[4];

    if(SDL_RWread(file, reinterpret_cast<char *>(size), 1, 4) != 4)
        return false;

#define UINT(d) static_cast<unsigned int>(d)
    data->width = ((UINT(size[0]) & 0x00FF) | ((UINT(size[1]) << 8) & 0xFF00));
    data->height = ((UINT(size[2]) & 0x00FF) | ((UINT(size[3]) << 8) & 0xFF00));
#undef UINT

    // Attempt to find a comment in first 4096 bytes
    size_t passed_bytes = 4096;
    uint8_t comment_bytes[2] = {0, 0};
    uint8_t comment_line[256];

    do
    {
        comment_bytes[0] = comment_bytes[1];

        if(SDL_RWread(file, comment_bytes + 1, 1, 1) != 1)
            break;

        if(SDL_memcmp(comment_bytes, "\x21\xFE", 2) == 0)
        {
            if(SDL_RWread(file, comment_bytes, 1, 1) != 1)
                break;

            if(SDL_RWread(file, comment_line, 1, comment_bytes[0]) != comment_bytes[0])
                break;

            comment = std::string((char*)comment_line, (size_t)comment_bytes[0]);
            parseComment(comment, data);
            break;
        }

        --passed_bytes;
    } while(passed_bytes > 0);

    // Still valid since the size is alrady taken!
    return true;
}

static bool tryBMP(SDL_RWops* file, uint32_t *w, uint32_t *h)
{
    SDL_RWseek(file, 0, RW_SEEK_SET);
    const char *BMP = "BM";
    char magic[2];

    if(SDL_RWread(file, magic, 1, 2) != 2)
        return false;

    if(SDL_strncmp(magic, BMP, 2) != 0)
        return false;

    unsigned char size[8];

    if(SDL_RWseek(file, 18, RW_SEEK_SET) < 0)
        return false;

    if(SDL_RWread(file, reinterpret_cast<char *>(size), 1, 8) != 8)
        return false;

#define UINT(d) static_cast<unsigned int>(d)
    *w = ((UINT(size[0]) & 0xFF) | ((UINT(size[1]) << 8) & 0xFF00) |
         ((UINT(size[2]) << 16) & 0xFF0000) | ((UINT(size[3]) << 24) & 0xFF000000));

    *h = ((UINT(size[4]) & 0xFF) | ((UINT(size[5]) << 8) & 0xFF00) |
         ((UINT(size[6]) << 16) & 0xFF0000) | ((UINT(size[7]) << 24) & 0xFF000000));
#undef UINT

    return true;
}

static bool tryPNG(SDL_RWops* file, PGE_ImageInfo::ImageData *data)
{
    SDL_RWseek(file, 0, RW_SEEK_SET);
    const char *PNG  = "\211PNG\r\n\032\n";
    const char *IHDR = "IHDR";
    const char *tEXt = "tEXt";
    const char *comment_key = "Comment";
    char magic[8];
    unsigned char pdata[1024];
    bool got_ihdr = false;
    bool got_comment = false;
    unsigned int chunk_size = 0;
    std::string comment_data;

#define UINT(d) static_cast<unsigned int>(d)
#define UINTBE(d, off) ((UINT(d[3 + off]) & 0xFF) | ((UINT(d[2 + off]) << 8) & 0xFF00) | ((UINT(d[1 + off]) << 16) & 0xFF0000) | ((UINT(d[off]) << 24) & 0xFF000000));

    if(SDL_RWread(file, magic, 1, 8) != 8)
        return false;

    if(SDL_strncmp(magic, PNG, 8) != 0)
        return false;

    while(!got_ihdr || !got_comment)
    {
        if(SDL_RWread(file, magic, 1, 8) != 8)
            break;

        chunk_size = UINTBE(magic, 0);

        if(SDL_strncmp(magic + 4, IHDR, 4) == 0)
        {
            if(chunk_size >= 1024)
                return false; // Too large!

            if(SDL_RWread(file, reinterpret_cast<char *>(pdata), 1, chunk_size) != chunk_size)
                return false;

            data->width = UINTBE(pdata, 0);
            data->height = UINTBE(pdata, 4);
            got_ihdr = true;

            // Skip CRC sum
            SDL_RWseek(file, 4, RW_SEEK_CUR);
        }
        else if(SDL_strncmp(magic + 4, tEXt, 4) == 0)
        {
            if(chunk_size >= 1024)
                return false; // Too large!

            SDL_memset(pdata, 0, sizeof(pdata));

            if(SDL_RWread(file, reinterpret_cast<char *>(pdata), 1, chunk_size) != chunk_size)
                return false;

            if(SDL_memcmp(pdata, comment_key, 8) != 0)
                continue; // Not ours chunk!

            comment_data = std::string((char*)pdata + 8, chunk_size - 8);
            parseComment(comment_data, data);
            got_comment = true;

            // Skip CRC sum
            SDL_RWseek(file, 4, RW_SEEK_CUR);
        }
        else
        {
            // Skip to next chunk and the CRC sum
            SDL_RWseek(file, chunk_size + 4, RW_SEEK_CUR);
        }
    }

#undef UINT

    return got_ihdr;
}

static bool tryQOI(SDL_RWops* file, PGE_ImageInfo::ImageData *data)
{
    SDL_RWseek(file, 0, RW_SEEK_SET);
    const char *qoif = "qoif";
    char header[14];

    if(SDL_RWread(file, header, 1, 14) != 14)
        return false;

    if(SDL_memcmp(&header[0], qoif, 4) != 0)
        return false;

    // check channels valid
    if(header[12] != 3 && header[12] != 4)
        return false;

    // check colorspace valid
    if(header[13] != 0 && header[13] != 1)
        return false;

#define UINT(d) static_cast<unsigned int>(d)
    data->width = ((UINT(header[7]) & 0xFF) | ((UINT(header[6]) << 8) & 0xFF00) |
         ((UINT(header[5]) << 16) & 0xFF0000) | ((UINT(header[4]) << 24) & 0xFF000000));

    data->height = ((UINT(header[11]) & 0xFF) | ((UINT(header[10]) << 8) & 0xFF00) |
         ((UINT(header[9]) << 16) & 0xFF0000) | ((UINT(header[8]) << 24) & 0xFF000000));
#undef UINT

    // mark of a 1x texture
    if(header[13] == 1)
        data->scale_factor = 2;
    else
        data->scale_factor = 1;

    return true;
}

static char *findJpegHead(char *src, size_t src_size)
{
    char *cur = src;
    const char **nd;

    const size_t hSize = 2;

    const char *heads[] =
    {
        /*EXIF*/ "\xFF\xE1", /* needed for bytes to skip */
        /*SOF0*/ "\xff\xc0", /*SOF1*/ "\xff\xc1", /*SOF2*/ "\xff\xc2",
        /*SOF9*/ "\xff\xc9", /*SOF10*/ "\xff\xca", /*COM*/"\xff\xfe",
        nullptr
    };

    while(src_size > 2)
    {
        nd = heads;
        while(*nd)
        {
            if(SDL_memcmp(cur, *nd, hSize) == 0)
            {
#ifdef IMGSIZE_DEBUG
                if(SDL_memcmp(*nd, "\xFF\xE1", 2) != 0)
                    printf("JPEG: got header: [%02X %02X]\n", (*nd)[0], (*nd)[1]);
#endif
                return cur;
            }
            nd++;
        }
        cur++;
        src_size -= 1;
    }
    return nullptr;
}

static bool tryJPEG(SDL_RWops* file, PGE_ImageInfo::ImageData *data)
{
#define JPEG_BUFFER_SIZE 1024
#define UINT(d) static_cast<unsigned int>(d)
#define BE16(arr, i) (((UINT(arr[i]) << 8) & 0xFF00) | (UINT(arr[i + 1]) & 0xFF))
    const char *JPG1  = "\xFF\xD8\xFF\xDB";
    const char *JPG2_1  = "\xFF\xD8\xFF\xE0", *JPG2_2  = "\x4A\x46\x49\x46\x00\x01";
    const char *JPG3_1  = "\xFF\xD8\xFF\xE1", *JPG3_2  = "\x45\x78\x69\x66\x00\x00";
    char magic[12], raw[JPEG_BUFFER_SIZE];
    char *head = nullptr;
    size_t chunk_size = 0;
    Sint64 pos;
    bool got_size = false;
    bool got_comment = false;
    std::string comment;

    SDL_RWseek(file, 0, RW_SEEK_SET);

    if(SDL_RWread(file, magic, 1, 10) != 10)
        return false;

    if(SDL_strncmp(magic, JPG1, 4) != 0 &&
      (SDL_strncmp(magic, JPG2_1, 4) != 0 && SDL_strncmp(magic + 6, JPG2_2, 6) != 0) &&
      (SDL_strncmp(magic, JPG3_1, 4) != 0 && SDL_strncmp(magic + 6, JPG3_2, 6) != 0))
        return false;

    while(!got_size || !got_comment)
    {
        SDL_memset(raw, 0, JPEG_BUFFER_SIZE);
        pos = SDL_RWtell(file);
        chunk_size = SDL_RWread(file, raw, 1, JPEG_BUFFER_SIZE);
        if(chunk_size == 0)
            break;

        head = findJpegHead(raw, JPEG_BUFFER_SIZE);
        if(head)
        {
            if(head + 20 >= raw + JPEG_BUFFER_SIZE)
            {
                SDL_RWseek(file, -20, RW_SEEK_CUR);
                continue; /* re-scan this place */
            }

            const Sint64 cur_pos = pos + (head - raw);
            const uint16_t chunk_size = BE16(head, 2);

            if(head + chunk_size + 2 >= raw + JPEG_BUFFER_SIZE)
            {
                SDL_RWseek(file, cur_pos, RW_SEEK_CUR);
                continue; /* re-scan this place */
            }

            if(SDL_memcmp(head, "\xff\xfe", 2) == 0) /* Commentary */
            {
                uint16_t comment_len = chunk_size;

                if(comment_len > 2)
                    comment_len -= 2;

                if(head + 4 + comment_len > raw + JPEG_BUFFER_SIZE) // Longer than buffer!
                {
                    off_t offset_size = JPEG_BUFFER_SIZE - (head - raw);
                    SDL_RWseek(file, -offset_size, RW_SEEK_CUR);
                    continue; /* re-scan this place */
                }

                comment = std::string(head + 4, comment_len);
                parseComment(comment, data);
                got_comment = true;
                SDL_RWseek(file, cur_pos + chunk_size + 2, RW_SEEK_SET);
            }
            else if(SDL_memcmp(head, "\xff\xc0", 2) == 0 ||
                    SDL_memcmp(head, "\xff\xc1", 2) == 0 ||
                    SDL_memcmp(head, "\xff\xc2", 2) == 0 ||
                    SDL_memcmp(head, "\xff\xc9", 2) == 0 ||
                    SDL_memcmp(head, "\xff\xca", 2) == 0) /* SOF */
            {
                data->height = BE16(head, 5);
                data->width = BE16(head, 7);
                got_size = true;
                SDL_RWseek(file, cur_pos + chunk_size + 2, RW_SEEK_SET);
            }
            else
            {
                // Just skip this!
                SDL_RWseek(file, cur_pos + chunk_size + 2, RW_SEEK_SET);
            }
        }
    }

    return got_size;
#undef BE16
#undef UINT
#undef JPEG_BUFFER_SIZE
}

bool PGE_ImageInfo::getImageSizeRW(SDL_RWops *image, uint32_t *w, uint32_t *h, int *errCode)
{
    ImageData data;
    bool ret = getImageDataRW(image, &data);

    if(w)
        *w = data.width;

    if(h)
        *h = data.height;

    if(!ret)
    {
        if(errCode)
            *errCode = data.errCode;
    }

    return ret;
}

bool PGE_ImageInfo::getImageSize(const PGEString &imagePath, uint32_t *w, uint32_t *h, int *errCode)
{
    if(errCode)
        *errCode = ERR_OK;

    std::string imgPath = PGEStringToStd(imagePath);

    SDL_RWops* image = Files::open_file(imgPath, "rb");

    if(!image)
    {
        if(errCode)
            *errCode = ERR_NOT_EXISTS;

        return false;
    }

    return getImageSizeRW(image, w, h, errCode);
}


PGEString PGE_ImageInfo::getMaskName(const PGEString &imageFileName)
{
    std::string mask = PGEStringToStd(imageFileName);
    //Make mask filename
    size_t dotPos = mask.find_last_of('.');

    if(dotPos == std::string::npos)
        mask.push_back('m');
    else
        mask.insert(mask.begin() + std::string::difference_type(dotPos), 'm');

    return StdToPGEString(mask);
}

bool PGE_ImageInfo::getImageDataRW(SDL_RWops *image, ImageData *data)
{
    bool ret = false;

    if(!data)
        return false;

    SDL_memset(data, 0, sizeof(ImageData));

    if(tryPNG(image, data))
        ret = true;
    else
    if(tryGIF(image, data))
        ret = true;
    else
    if(tryBMP(image, &data->width, &data->height))
        ret = true;
    else
    if(tryQOI(image, data))
        ret = true;
    else
    if(tryJPEG(image, data))
        ret = true;

    SDL_RWclose(image);

    if(!ret)
        data->errCode = ERR_UNSUPPORTED_FILETYPE;

    return ret;
}

bool PGE_ImageInfo::getImageData(const PGEString &imagePath, ImageData *data)
{
    if(data)
        data->errCode = ERR_OK;

    std::string imgPath = PGEStringToStd(imagePath);

    SDL_RWops* image = Files::open_file(imgPath, "rb");

    if(!image)
    {
        if(data)
            data->errCode = ERR_NOT_EXISTS;

        return false;
    }

    return getImageDataRW(image, data);
}
