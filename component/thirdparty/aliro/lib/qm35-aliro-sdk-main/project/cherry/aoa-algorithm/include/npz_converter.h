/*
 * Header file for NPZ file format parsing functionality
 *
 * SPDX-FileCopyrightText: Copyright (c) 2025 Qorvo, Inc.
 * SPDX-License-Identifier: LicenseRef-Qorvo-SDK-3
 */

#ifndef NPZ_H
#define NPZ_H

#include "common_params.h"

#include <stdio.h>

/* NPZ File Format Constants */
#define NPZ_ARRAY_HEADER_SIZE 256  // Size to check for NumPy array header
#define NPZ_MAX_FILENAME_LEN  1024 // Maximum length for filenames

/* Memory Buffer structure for NPZ parsing */
typedef struct
{
    uint8_t *data;
    size_t size;
    size_t position;
} MemBuffer;

/* NPZ file handling structure */
typedef struct
{
    double **data; // Dynamically allocated 2D array
    int rows;      // Number of rows
    int cols;      // Number of columns
} NPZData;

/**
 * @brief Load data from an NPZ file
 *
 * @param filepath Path to the NPZ file
 * @param array_name Name of the array in the NPZ file
 * @return NPZData* Pointer to the loaded data or NULL on failure
 */
NPZData *load_npz_data(const char *filepath, const char *array_name);

/**
 * @brief Free NPZ data structure
 *
 * @param npz_data Pointer to the NPZ data structure to free
 */
void free_npz_data(NPZData *npz_data);

/**
 * @brief Convert NPZ data to a double array
 *
 * @param filepath Path to the NPZ file
 * @param array_name Name of the array in the NPZ file
 * @param rows_out Pointer to store the number of rows
 * @return double** 2D array of doubles or NULL on failure
 */
double **convert_npz_to_double_array(const char *filepath, const char *array_name, int *rows_out);

/**
 * @brief Free a double array
 *
 * @param array Array to free
 * @param rows Number of rows in the array
 */
void free_double_array(double **array, int rows);

/**
 * @brief Create a lookup table from an NPZ file
 *
 * @param filepath Path to the NPZ file
 * @param array_name Name of the array in the NPZ file
 * @return LookupTable* Pointer to the created lookup table or NULL on failure
 */
LookupTable *create_lookup_table_from_npz(const char *filepath, const char *array_name);

#endif /* NPZ_H */
