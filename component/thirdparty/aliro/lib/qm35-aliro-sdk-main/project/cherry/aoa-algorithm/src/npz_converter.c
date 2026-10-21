/*
 * Implementation of NPZ file format parsing functionality
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#include "npz_converter.h"

#include "common_params.h"

#include <fcntl.h>
#include <qmalloc.h>
#include <stdio.h>
#include <string.h>
#include <unistd.h>

#define LAST_MOD_DATE_SIZE 4
#define CRC32_SIZE         12

/* NPZ Parsing Helper Functions */

MemBuffer *create_mem_buffer(size_t size)
{
    MemBuffer *buf = (MemBuffer *)qmalloc(sizeof(MemBuffer));
    if (!buf)
    {
        return NULL;
    }

    buf->data = (uint8_t *)qmalloc(size);
    if (!buf->data)
    {
        qfree(buf);
        return NULL;
    }

    buf->size     = size;
    buf->position = 0;
    return buf;
}

void free_mem_buffer(MemBuffer *buf)
{
    if (buf)
    {
        if (buf->data)
        {
            qfree(buf->data);
        }
        qfree(buf);
    }
}

static bool read_uint16(FILE *file, uint16_t *value)
{
    uint8_t bytes[2];
    if (fread(bytes, 1, 2, file) != 2)
    {
        return false;
    }
    *value = (uint16_t)bytes[0] | ((uint16_t)bytes[1] << 8);
    return true;
}

static bool skip_bytes(FILE *file, size_t count)
{
    return fseek(file, count, SEEK_CUR) == 0;
}

/* Helper function to extract buffer from NPZ file */
static MemBuffer *extract_buffer_from_file(FILE *file, const char *array_name)
{
    char filename[NPZ_MAX_FILENAME_LEN] = {0};
    bool found_array                    = false;
    uint32_t data_offset                = 0;
    uint32_t data_size                  = 0;
    uint16_t compression_method, filename_len, extra_field_len;
    char expected_name[NPZ_MAX_FILENAME_LEN];
    MemBuffer *buffer;
    unsigned char magic_bytes[4];

    while (!feof(file))
    {
        /* Read the signature for local file header */
        if (fread(magic_bytes, 1, 4, file) != 4)
        {
            break;
        }

        /* Check if this is a local file header (PK\x03\x04) */
        if (magic_bytes[0] == 'P' && magic_bytes[1] == 'K' && magic_bytes[2] == 0x03 &&
            magic_bytes[3] == 0x04)
        {
            /* Skip version and bitflags */
            if (!skip_bytes(file, 4))
            {
                break;
            }

            /* Compression method (should be 0 for no compression or 8 for deflate) */
            if (!read_uint16(file, &compression_method))
            {
                break;
            }

            /* Skip last modification time and date / Skip CRC32, compressed size, uncompressed size
             */
            if (!skip_bytes(file, LAST_MOD_DATE_SIZE + CRC32_SIZE))
                break;

            if (!read_uint16(file, &filename_len) || filename_len >= NPZ_MAX_FILENAME_LEN)
            {
                break;
            }

            if (!read_uint16(file, &extra_field_len))
                break;

            memset(filename, 0, NPZ_MAX_FILENAME_LEN);
            if (fread(filename, 1, filename_len, file) != filename_len)
                break;

            snprintf(expected_name, NPZ_MAX_FILENAME_LEN, "%s.npy", array_name);

            if (strcmp(filename, expected_name) == 0)
            {
                if (!skip_bytes(file, extra_field_len))
                    break;

                /* Remember the current position (start of data) */
                data_offset = ftell(file);

                /* Get file size to determine data size */
                fseek(file, 0, SEEK_END);
                data_size = ftell(file) - data_offset;

                found_array = true;
                break;
            }

            if (!skip_bytes(file, extra_field_len))
                break;
        }
        else
        {
            if (!skip_bytes(file, 4))
                break;
        }
    }

    if (!found_array)
    {
        return NULL;
    }

    /* Position at the start of the array data */
    fseek(file, data_offset, SEEK_SET);

    buffer = create_mem_buffer(data_size);
    if (!buffer)
    {
        return NULL;
    }

    if (fread(buffer->data, 1, data_size, file) != data_size)
    {
        free_mem_buffer(buffer);
        return NULL;
    }

    return buffer;
}

/* NPZ Data Handling Functions */
NPZData *load_npz_data(const char *filepath, const char *array_name)
{
    FILE *file;
    MemBuffer *buffer;
    uint16_t header_len;
    char header_str[NPZ_ARRAY_HEADER_SIZE + 1] = {0};
    char *shape_start;
    char *shape_open;
    char *shape_close;
    int rows = 0, cols = 0;
    char *comma;
    char *dtype_start;
    bool is_float32, is_float64;
    int element_size;
    NPZData *npz_data;
    int i;
    char row_str[16] = {0};
    char col_str[16] = {0};
    int row_len, col_len;

    file = fopen(filepath, "rb");
    if (!file)
    {
        return NULL;
    }

    buffer = extract_buffer_from_file(file, array_name);

    fclose(file);

    if (!buffer)
    {
        return NULL;
    }

    /* Validation of buffer size */
    if (buffer->size < 10)
    {
        free_mem_buffer(buffer);
        return NULL;
    }

    /* Check magic string - properly handle the magic byte and the "NUMPY" string */
    if (buffer->size < 10 || memcmp(buffer->data + 1, "NUMPY", 5) != 0)
    {
        free_mem_buffer(buffer);
        return NULL;
    }

    /* Skip magic (6 bytes) and version (2 bytes) */
    buffer->position = 8;

    /* Get header length (little-endian 2 bytes) */
    header_len = buffer->data[buffer->position] | (buffer->data[buffer->position + 1] << 8);
    buffer->position += 2;

    if (header_len > NPZ_ARRAY_HEADER_SIZE)
    {
        free_mem_buffer(buffer);
        return NULL;
    }
    memcpy(header_str, buffer->data + buffer->position, header_len);
    buffer->position += header_len;

    /* Parse header to determine array shape */
    shape_start = strstr(header_str, "'shape'");
    if (!shape_start)
    {
        free_mem_buffer(buffer);
        return NULL;
    }

    /* Find opening parenthesis after shape */
    shape_open = strchr(shape_start, '(');
    if (!shape_open)
    {
        free_mem_buffer(buffer);
        return NULL;
    }

    /* Find closing parenthesis */
    shape_close = strchr(shape_open, ')');
    if (!shape_close)
    {
        free_mem_buffer(buffer);
        return NULL;
    }

    comma = strchr(shape_open, ',');
    if (comma && comma < shape_close)
    {
        /* Extract rows and columns */
        row_len = (comma - shape_open - 1) < 15 ? (comma - shape_open - 1) : 15;
        strncpy(row_str, shape_open + 1, row_len);
        row_str[row_len] = '\0';

        /* Extract column number */
        col_len = (shape_close - comma - 1) < 15 ? (shape_close - comma - 1) : 15;
        strncpy(col_str, comma + 1, col_len);
        col_str[col_len] = '\0';

        rows = atoi(row_str);
        cols = atoi(col_str);
    }
    else
    {
        free_mem_buffer(buffer);
        return NULL;
    }

    if (rows <= 0 || cols <= 0)
    {
        free_mem_buffer(buffer);
        return NULL;
    }

    /* Check if data type is compatible (float32/float64) */
    dtype_start = strstr(header_str, "'descr'");
    if (!dtype_start)
    {
        free_mem_buffer(buffer);
        return NULL;
    }
    is_float32 = strstr(dtype_start, "'<f4'") != NULL || strstr(dtype_start, "'f4'") != NULL;
    is_float64 = strstr(dtype_start, "'<f8'") != NULL || strstr(dtype_start, "'f8'") != NULL;
    if (!(is_float32 || is_float64))
    {
        free_mem_buffer(buffer);
        return NULL;
    }
    element_size = is_float32 ? 4 : 8;

    /* Check if we have enough data */
    if (buffer->position + (rows * cols * element_size) > buffer->size)
    {
        free_mem_buffer(buffer);
        return NULL;
    }

    /* Create the output NPZData structure */
    npz_data = (NPZData *)qmalloc(sizeof(NPZData));
    if (!npz_data)
    {
        free_mem_buffer(buffer);
        return NULL;
    }

    npz_data->rows = rows;
    npz_data->cols = cols;
    npz_data->data = (double **)qmalloc(rows * sizeof(double *));
    if (!npz_data->data)
    {
        qfree(npz_data);
        free_mem_buffer(buffer);
        return NULL;
    }

    for (int i = 0; i < rows; i++)
    {
        npz_data->data[i] = (double *)qmalloc(cols * sizeof(double));
        if (!npz_data->data[i])
        {
            for (int j = 0; j < i; j++)
            {
                qfree(npz_data->data[j]);
            }
            qfree(npz_data->data);
            qfree(npz_data);
            free_mem_buffer(buffer);
            return NULL;
        }
    }

    for (i = 0; i < rows; i++)
    {
        int j;
        for (j = 0; j < cols; j++)
        {
            size_t offset = buffer->position + ((i * cols + j) * element_size);

            if (is_float32)
            {
                /* Convert float32 to double */
                uint32_t raw_val;
                float float_val;
                memcpy(&raw_val, buffer->data + offset, 4);
                memcpy(&float_val, &raw_val, 4);
                npz_data->data[i][j] = (double)float_val;
            }
            else
            {
                uint64_t raw_val;
                memcpy(&raw_val, buffer->data + offset, 8);
                memcpy(&npz_data->data[i][j], &raw_val, 8);
            }
        }
    }

    free_mem_buffer(buffer);
    return npz_data;
}

void free_npz_data(NPZData *npz_data)
{
    if (!npz_data)
    {
        return;
    }

    if (npz_data->data)
    {
        for (int i = 0; i < npz_data->rows; i++)
        {
            if (npz_data->data[i])
            {
                qfree(npz_data->data[i]);
            }
        }
        qfree(npz_data->data);
    }

    qfree(npz_data);
}

void free_double_array(double **array, int rows)
{
    int i;

    if (!array)
    {
        return;
    }

    for (i = 0; i < rows; i++)
    {
        if (array[i])
        {
            qfree(array[i]);
        }
    }

    qfree(array);
}

LookupTable *create_lookup_table_from_npz(const char *filepath, const char *array_name)
{
    NPZData *npz_data;
    LookupTable *lut;
    int i, j;
    FILE *test_file;

    test_file = fopen(filepath, "rb");
    if (!test_file)
    {
        return NULL;
    }
    fclose(test_file);

    npz_data = load_npz_data(filepath, array_name);
    if (!npz_data || npz_data->cols != LUT_COLS)
    {
        return NULL;
    }

    lut = (LookupTable *)qmalloc(sizeof(LookupTable));
    if (!lut)
    {
        free_npz_data(npz_data);
        return NULL;
    }

    lut->rows = npz_data->rows;
    lut->cols = npz_data->cols; /* We expect 4 columns [AOA, PDOA1, PDOA2, PDOA3] */

    lut->data = (double *)qmalloc(lut->rows * lut->cols * sizeof(double));
    if (!lut->data)
    {
        free_npz_data(npz_data);
        qfree(lut);
        return NULL;
    }

    for (i = 0; i < lut->rows; i++)
    {
        for (j = 0; j < lut->cols; j++)
        {
            lut->data[i * lut->cols + j] = npz_data->data[i][j];
        }
    }

    free_npz_data(npz_data);

    return lut;
}
