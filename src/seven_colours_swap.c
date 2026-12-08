// Seven-String Guitar (seven.h): the low B swap of the colours part (seven_colours_swap.h). Pure logic.
#include <string.h>

#include "seven_colours_swap.h"

static uint8_t *pointer_at(const seven_swap_tables *t, int mode, int kind, int column) {
  return t->ptrs + (size_t)((mode * SEVEN_SWAP_KINDS + kind) * SEVEN_SWAP_COLUMNS + column) * (size_t)t->ptr_size;
}

static uint8_t *v_at(const seven_swap_tables *t, int mode, int kind, int column) {
  return t->uvs + (size_t)((mode * SEVEN_SWAP_KINDS + kind) * SEVEN_SWAP_COLUMNS + column) * 4;
}

static uint64_t get_ptr(const seven_swap_tables *t, const uint8_t *at) {
  if (t->ptr_size == 8) {
    uint64_t v;
    memcpy(&v, at, 8);
    return v;
  }
  uint32_t v;
  memcpy(&v, at, 4);
  return v;
}

static void put_ptr(const seven_swap_tables *t, uint8_t *at, uint64_t v) {
  if (t->ptr_size == 8) {
    memcpy(at, &v, 8);
  } else {
    uint32_t w = (uint32_t)v;
    memcpy(at, &w, 4);
  }
}

static int is_uv_kind(const int *kinds, int n, int kind) {
  for (int i = 0; i < n; i++)
    if (kinds[i] == kind) return 1;
  return 0;
}

void seven_swap_apply(seven_swap *s, const seven_swap_tables *t, const void *owner, const int *uv_kinds, int n_uv,
                      int high_c) {
  if (s->swapped && s->owner == owner) return;
  for (int m = 0; m < SEVEN_SWAP_MODES; m++)
    for (int k = 0; k < SEVEN_SWAP_KINDS; k++) {
      uint8_t *p[2] = {pointer_at(t, m, k, SEVEN_SWAP_LOW_B), pointer_at(t, m, k, SEVEN_SWAP_HIGH_C)};
      uint8_t *v[2] = {v_at(t, m, k, SEVEN_SWAP_LOW_B), v_at(t, m, k, SEVEN_SWAP_HIGH_C)};
      for (int c = 0; c < 2; c++) {
        s->saved_ptr[c][m][k] = get_ptr(t, p[c]);
        memcpy(&s->saved_uv[c][m][k], v[c], 4);
      }
      const int uv = is_uv_kind(uv_kinds, n_uv, k);
      if (high_c) {
        put_ptr(t, p[1], s->saved_ptr[0][m][k]);
        if (uv) memcpy(v[1], &s->saved_uv[0][m][k], 4);
      }
      put_ptr(t, p[0], get_ptr(t, pointer_at(t, m, k, SEVEN_SWAP_SOURCE)));
      if (uv) memcpy(v[0], v_at(t, m, k, SEVEN_SWAP_SOURCE), 4);
      for (int c = 0; c < 2; c++) {
        s->swapped_ptr[c][m][k] = get_ptr(t, p[c]);
        memcpy(&s->swapped_uv[c][m][k], v[c], 4);
      }
    }
  s->swapped = 1;
  s->owner = owner;
}

void seven_swap_restore(seven_swap *s, const seven_swap_tables *t, const void *owner) {
  if (!s->swapped) return;
  if (s->owner == owner)
    for (int c = 0; c < 2; c++)
      for (int m = 0; m < SEVEN_SWAP_MODES; m++)
        for (int k = 0; k < SEVEN_SWAP_KINDS; k++) {
          const int column = c ? SEVEN_SWAP_HIGH_C : SEVEN_SWAP_LOW_B;
          uint8_t *p = pointer_at(t, m, k, column), *v = v_at(t, m, k, column);
          uint32_t uv;
          if (get_ptr(t, p) == s->swapped_ptr[c][m][k]) put_ptr(t, p, s->saved_ptr[c][m][k]);
          memcpy(&uv, v, 4);
          if (uv == s->swapped_uv[c][m][k]) memcpy(v, &s->saved_uv[c][m][k], 4);
        }
  s->swapped = 0;
  s->owner = NULL;
}
