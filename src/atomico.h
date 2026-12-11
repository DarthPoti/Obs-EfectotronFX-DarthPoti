/*
 * EfectotronFX by DarthPoti - operaciones atomicas propias
 * Copyright (C) 2026 DarthPoti
 * SPDX-License-Identifier: GPL-3.0-or-later
 *
 * No usamos os_atomic_* de libobs: en Windows esas cabeceras llaman a
 * intrinsecos de MSVC (__iso_volatile_load32) que MinGW no tiene; el
 * plugin acababa pidiendoselos a obs.dll y en Windows NO cargaba.
 * Las de GCC/Clang valen en los tres sistemas.
 */
#pragma once

static inline long efx_atomic_load_long(volatile long *p)
{
	return __atomic_load_n(p, __ATOMIC_SEQ_CST);
}

static inline void efx_atomic_set_long(volatile long *p, long v)
{
	__atomic_store_n(p, v, __ATOMIC_SEQ_CST);
}

/* devuelve el valor anterior */
static inline long efx_atomic_exchange_long(volatile long *p, long v)
{
	return __atomic_exchange_n(p, v, __ATOMIC_SEQ_CST);
}

/* devuelven el valor nuevo, como os_atomic_inc/dec_long */
static inline long efx_atomic_inc_long(volatile long *p)
{
	return __atomic_add_fetch(p, 1, __ATOMIC_SEQ_CST);
}

static inline long efx_atomic_dec_long(volatile long *p)
{
	return __atomic_sub_fetch(p, 1, __ATOMIC_SEQ_CST);
}
