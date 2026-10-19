/*
 * Copyright (c) 2019-2026 Beijing Hanwei Innovation Technology Ltd. Co. and
 * its subsidiaries and affiliates (collectly called MKSEMI).
 *
 * All rights reserved.
 *
 * Redistribution and use in source and binary forms, with or without
 * modification, are permitted provided that the following conditions are met:
 *
 * 1. Redistributions of source code must retain the above copyright notice,
 *    this list of conditions and the following disclaimer.
 *
 * 2. Redistributions in binary form, except as embedded into an MKSEMI
 *    integrated circuit in a product or a software update for such product,
 *    must reproduce the above copyright notice, this list of conditions and
 *    the following disclaimer in the documentation and/or other materials
 *    provided with the distribution.
 *
 * 3. Neither the name of MKSEMI nor the names of its contributors may be used
 *    to endorse or promote products derived from this software without
 *    specific prior written permission.
 *
 * 4. This software, with or without modification, must only be used with a
 *    MKSEMI integrated circuit.
 *
 * 5. Any software provided in binary form under this license must not be
 *    reverse engineered, decompiled, modified and/or disassembled.
 *
 * THIS SOFTWARE IS PROVIDED BY MKSEMI "AS IS" AND ANY EXPRESS OR IMPLIED
 * WARRANTIES, INCLUDING, BUT NOT LIMITED TO, THE IMPLIED WARRANTIES OF
 * MERCHANTABILITY, NONINFRINGEMENT, AND FITNESS FOR A PARTICULAR PURPOSE ARE
 * DISCLAIMED. IN NO EVENT SHALL MKSEMI OR CONTRIBUTORS BE LIABLE FOR ANY
 * DIRECT, INDIRECT, INCIDENTAL, SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES
 * (INCLUDING, BUT NOT LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES;
 * LOSS OF USE, DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND
 * ON ANY THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
 * (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE OF
 * THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
 */

#ifndef MK_LIST_H_
#define MK_LIST_H_

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>

/**
 * @addtogroup MK_OS_KERNEL
 * @{
 */

/** Structure of an element header in the list */
struct mk_list_elem
{
    struct mk_list_elem *next;
};

typedef struct mk_list_elem mk_list_elem_t;

/* structure of a list */
struct mk_list
{
    /* pointer to first element of the list */
    mk_list_elem_t *first;
    /* pointer to the last element */
    mk_list_elem_t *last;
};

typedef struct mk_list mk_list_t;

#ifdef __cplusplus
extern "C" {
#endif

/**
 * @brief Macro for iterating over each element in the list.
 *
 * @param[in] list           Pointer to the list structure.
 * @param[in] elem           Pointer variable to hold the current element during iteration.
 */
#define MK_LIST_FOR_EACH(list, elem) for ((elem) = (list)->first; (elem) != NULL; (elem) = (elem)->next)

/**
 * @brief Macro for removing a specific element from the list.
 *
 * @param[in] list           Pointer to the list structure.
 * @param[in] elem           Pointer to the element to be removed.
 */
#define MK_LIST_POP(list, elem) mk_list_extract(list, elem);

/**
 * @brief Set the list to its default state.
 *
 * @param[in] list           Pointer to the list structure.
 */
void mk_list_init(mk_list_t *list);

/**
 * @brief Insert an element at the end of the list.
 *
 * @param[in] list           Pointer to the list structure.
 * @param[in] list_elem      Pointer to the header of the element to be added to the list.
 */
void mk_list_push_back(mk_list_t *list, mk_list_elem_t *list_elem);

/**
 * @brief Attach a sequence of elements at the list's end.
 *
 * @note The appended elements must already be linked.
 *
 * @param[in] list           Pointer to the list structure.
 * @param[in] first_elem     Pointer to the first element in the sequence to be appended.
 * @param[in] last_elem      Pointer to the last element in the sequence to be appended.
 */
void mk_list_push_back_sublist(mk_list_t *list, mk_list_elem_t *first_elem, mk_list_elem_t *last_elem);

/**
 * @brief Add an element to the beginning of the list.
 * @param[in] list           Pointer to the list structure.
 * @param[in] list_elem      Pointer to the header of the element to add to the front.
 */
void mk_list_push_front(mk_list_t *list, mk_list_elem_t *list_elem);

/**
 * @brief Remove and return the first element from the list.
 * @param[in] list           Pointer to the list structure.
 * @return Pointer to the removed element, or NULL if the list is empty.
 */
mk_list_elem_t *mk_list_pop_front(mk_list_t *list);

/**
 * @brief Find and remove a specific element from the list.
 *
 * @param[in] list           Pointer to the list structure.
 * @param[in] list_elem      Pointer to the element to be removed.
 * @return true if the element is successfully found and removed, false if not.
 */
bool mk_list_extract(mk_list_t *list, mk_list_elem_t *list_elem);

/**
 * @brief Remove an element that follows a known element in the list.
 *
 * @note The target element must immediately follow the reference element.
 *
 * @param[in] list         Pointer to the list structure.
 * @param[in] elem_refer   Pointer to the reference element.
 * @param[in] elem_remove  Pointer to the element to be removed.
 */
void mk_list_extract_after(mk_list_t *list, mk_list_elem_t *elem_refer, mk_list_elem_t *elem_remove);

/**
 * @brief Remove a linked group of elements that follows a known element.
 *
 * @note The group of elements must be contiguous and linked, starting right after the reference element.
 * @param[in]  list           Pointer to the list structure.
 * @param[in]  elem_refer     Pointer to the reference element.
 * @param[in]  elem_last      Pointer to the last element to be removed.
 */
void mk_list_extract_sublist(mk_list_t *list, mk_list_elem_t *elem_refer, mk_list_elem_t *elem_last);

/**
 * @brief Search for a specific element in the list.
 *
 * @param[in] list    Pointer to the list structure.
 * @param[in] elem    Pointer to the element being searched for.
 *
 * @return true if the element is found, false otherwise.
 */
bool mk_list_find(mk_list_t *list, mk_list_elem_t *elem);

/**
 * @brief Combine two lists into one.
 *
 * @note This function moves the contents of list2 to the end of list1, then clears list2.
 *
 * @param[in] list1    Pointer to the main list.
 * @param[in] list2    Pointer to the list2 to be appended to list1.
 */
void mk_list_merge(mk_list_t *list1, mk_list_t *list2);

/**
 * @brief Insert an element into the list before a specified element.
 *
 * @param[in] list          Pointer to the list structure.
 * @param[in] elem_refer    Pointer to the reference element before which the new element is added.
 * @param[in] elem_add      Pointer to the new element to be inserted.
 */
void mk_list_insert_before(mk_list_t *list, mk_list_elem_t *elem_refer, mk_list_elem_t *elem_add);

/**
 * @brief Insert an element into the list after a specified element.
 *
 * @param[in] list          Pointer to the list structure.
 * @param[in] elem_refer    Pointer to the reference element after which the new element is inserted.
 * @param[in] elem_add      Pointer to the new element to be added.
 */
void mk_list_insert_after(mk_list_t *list, mk_list_elem_t *elem_refer, mk_list_elem_t *elem_add);

/**
 * @brief Count the number of elements in the list.
 *
 * @param[in] list    Pointer to the list structure.
 *
 * @return The total number of elements in the list.
 */
uint16_t mk_list_size(mk_list_t *list);

/**
 * @brief Check whether the list is empty.
 *
 * @param[in] list    Pointer to the list structure.
 *
 * @return true if the list has no elements, false otherwise.
 */
static inline bool mk_list_is_empty(const mk_list_t *const list)
{
    return (list->first == NULL);
}

/**
 * @brief Get the first element from the list without removing it.
 *
 * @param[in] list    Pointer to the list structure.
 *
 * @return Pointer to the first element, or NULL if the list is empty.
 */
static inline mk_list_elem_t *mk_list_pick(const mk_list_t *const list)
{
    return (list->first);
}

/**
 *
 * @brief Return the next element in the list.
 *
 * @param[in] elem    Pointer to the current element.
 *
 * @return Pointer to the next element in the list.
 *
 */
static inline mk_list_elem_t *mk_list_next(const mk_list_elem_t *const elem)
{
    return (elem->next);
}

#ifdef __cplusplus
}
#endif

/**
 * @}
 */

#endif /* MK_LIST_H_ */
