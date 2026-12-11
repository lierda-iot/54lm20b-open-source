/** @file cst820_protocol.h
 * @brief Decode the CST820 register-0 report independently of the transport.
 */
#ifndef CST820_PROTOCOL_H
#define CST820_PROTOCOL_H
#include "cst820.h"
#include <stddef.h>
/** @return 0 on a valid press/release, or a negative errno. */
int cst820_decode(const uint8_t *frame, size_t length, struct cst820_sample *sample);
#endif
