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

#include "mk_list.h"
#include "uh_debug.h"

#define MK_ASSERT(exp, msg, ...)   UH_ASSERT(exp, msg, ##__VA_ARGS__)

void mk_list_init(mk_list_t *list)
{
    list->first = NULL;
    list->last = NULL;
}

void mk_list_push_back(mk_list_t *list, mk_list_elem_t *list_elem)
{
    MK_ASSERT(list_elem != NULL, "Invalid list elem");

    if (mk_list_is_empty(list))
    {
        list->first = list_elem;
    }
    else
    {
        list->last->next = list_elem;
    }

    list->last = list_elem;
    list_elem->next = NULL;
}

void mk_list_push_back_sublist(mk_list_t *list, mk_list_elem_t *first_elem, mk_list_elem_t *last_elem)
{
    MK_ASSERT(first_elem != NULL, "Invalid first elem");
    MK_ASSERT(last_elem != NULL, "Invalid last elem");

    if (mk_list_is_empty(list))
    {
        list->first = first_elem;
    }
    else
    {
        list->last->next = first_elem;
    }

    list->last = last_elem;
    last_elem->next = NULL;
}

void mk_list_push_front(mk_list_t *list, mk_list_elem_t *list_elem)
{
    MK_ASSERT(list_elem != NULL, "Invalid list elem");

    if (mk_list_is_empty(list))
    {
        list->last = list_elem;
    }

    list_elem->next = list->first;
    list->first = list_elem;
}

mk_list_elem_t *mk_list_pop_front(mk_list_t *list)
{
    mk_list_elem_t *element;

    element = list->first;
    if (element != NULL)
    {
        list->first = element->next;
        element->next = NULL;

        if (list->first == NULL)
        {
            list->last = list->first;
        }
    }

    return element;
}

bool mk_list_extract(mk_list_t *list, mk_list_elem_t *list_elem)
{
    bool found = false;

    MK_ASSERT(list_elem != NULL, "Invalid list elem");

    mk_list_elem_t *prev = NULL;
    mk_list_elem_t *curr = list->first;

    while (curr != NULL)
    {
        if (curr == list_elem)
        {
            found = true;
            break;
        }

        prev = curr;
        curr = curr->next;
    }

    if (found)
    {
        if (prev == NULL)
        {
            list->first = list_elem->next;
        }
        else
        {
            prev->next = list_elem->next;
        }

        if (list_elem == list->last)
        {
            list->last = prev;
        }
    }

    return found;
}

void mk_list_extract_after(mk_list_t *list, mk_list_elem_t *elem_refer, mk_list_elem_t *elem_remove)
{
    MK_ASSERT(elem_remove != NULL, "Invalid list remove elem");

    if (elem_refer == NULL)
    {
        MK_ASSERT(elem_remove == list->first, "Elements not adjacent");

        list->first = list->first->next;
    }
    else
    {
        MK_ASSERT(elem_remove == elem_refer->next, "Elements not adjacent");

        elem_refer->next = elem_remove->next;
    }

    if (elem_remove == list->last)
    {
        list->last = elem_refer;
    }
}

void mk_list_extract_sublist(mk_list_t *list, mk_list_elem_t *elem_refer, mk_list_elem_t *elem_last)
{
    MK_ASSERT(elem_last != NULL, "Invalid list elem last");

    if (elem_refer == NULL)
    {
        list->first = elem_last->next;
    }
    else
    {
        elem_refer->next = elem_last->next;
    }

    if (elem_last == list->last)
    {
        list->last = elem_refer;
    }
}

bool mk_list_find(mk_list_t *list, mk_list_elem_t *elem)
{
    mk_list_elem_t *tmp_list_elem;

    tmp_list_elem = list->first;

    while ((tmp_list_elem != elem) && (tmp_list_elem != NULL))
    {
        tmp_list_elem = tmp_list_elem->next;
    }

    return (tmp_list_elem == elem);
}

void mk_list_merge(mk_list_t *list1, mk_list_t *list2)
{
    MK_ASSERT(!mk_list_is_empty(list2), "Invalid list");

    if (mk_list_is_empty(list1))
    {
        list1->first = list2->first;
        list1->last = list2->last;
    }
    else
    {
        list1->last->next = list2->first;
        list1->last = list2->last;
    }

    list2->first = NULL;
}

void mk_list_insert_before(mk_list_t *list, mk_list_elem_t *elem_refer, mk_list_elem_t *elem_add)
{
    MK_ASSERT(elem_add != NULL, "Invalid list elem add");

    if (elem_refer == NULL)
    {
        mk_list_push_front(list, elem_add);
    }
    else
    {
        mk_list_elem_t *tmp_list_prev_elem = NULL;
        mk_list_elem_t *tmp_list_curr_elem;

        tmp_list_curr_elem = list->first;

        while ((tmp_list_curr_elem != elem_refer) && (tmp_list_curr_elem != NULL))
        {
            tmp_list_prev_elem = tmp_list_curr_elem;
            tmp_list_curr_elem = tmp_list_curr_elem->next;
        }

        if (tmp_list_prev_elem == NULL)
        {
            mk_list_push_front(list, elem_add);
        }
        else
        {
            tmp_list_prev_elem->next = elem_add;
            elem_add->next = tmp_list_curr_elem;
        }
    }
}

void mk_list_insert_after(mk_list_t *list, mk_list_elem_t *elem_refer, mk_list_elem_t *elem_add)
{
    MK_ASSERT(elem_add != NULL, "Invalid list elem add");

    if (elem_refer == NULL)
    {
        mk_list_push_back(list, elem_add);
    }
    else
    {
        mk_list_elem_t *tmp_list_curr_elem;

        tmp_list_curr_elem = list->first;

        while ((tmp_list_curr_elem != elem_refer) && (tmp_list_curr_elem != NULL))
        {
            tmp_list_curr_elem = tmp_list_curr_elem->next;
        }

        if (tmp_list_curr_elem == NULL)
        {
            mk_list_push_back(list, elem_add);
        }
        else
        {
            if (!tmp_list_curr_elem->next)
            {
                list->last = elem_add;
            }

            elem_add->next = tmp_list_curr_elem->next;
            tmp_list_curr_elem->next = elem_add;
        }
    }
}

uint16_t mk_list_size(mk_list_t *list)
{
    uint16_t count = 0;
    mk_list_elem_t *tmp_list_elem = list->first;

    while (tmp_list_elem != NULL)
    {
        tmp_list_elem = tmp_list_elem->next;
        count++;
    }

    return count;
}
