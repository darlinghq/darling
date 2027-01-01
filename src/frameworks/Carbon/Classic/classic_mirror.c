/* SPDX-License-Identifier: GPL-3.0-only */
/* Sources: Inside Macintosh: More Macintosh Toolbox, Resource Manager (CurMap, ResLoad, ResErr as globals); Inside Macintosh:
   Memory (MemErr, TheZone). */
#include "classic_mirror.h"

/* ResLoad is a Boolean byte; the 68k may store any nonzero value for TRUE. */
#define RES_LOAD_TRUE 1

static void pull_res_load(struct classic_mirror *m)
{
	if (m->carbon->res_load)
		m->res_load = m->carbon->res_load(m->carbon->ctx) ? RES_LOAD_TRUE : 0;
	classic_LMSetResLoad(m->lm, m->res_load);
}

void classic_mirror_init(struct classic_mirror *m, const struct classic_carbon *carbon, struct classic_lm *lm, struct classic_mem *mem)
{
	m->carbon = carbon;
	m->lm = lm;
	m->mem = mem;
	m->qd = NULL;
	m->res_load = RES_LOAD_TRUE;  /* Carbon starts with resources loading */
	m->cur_map = carbon->cur_res_file(carbon->ctx);
	classic_LMSetCurMap(lm, m->cur_map);
	pull_res_load(m);
	m->the_zone = mem->the_zone;
	classic_LMSetTheZone(lm, m->the_zone);
	m->mem_err = carbon->mem_error(carbon->ctx);
	m->res_err = carbon->res_error(carbon->ctx);
	classic_LMSetMemErr(lm, m->mem_err);
	classic_LMSetResErr(lm, m->res_err);
}

void classic_mirror_attach_qd(struct classic_mirror *m, struct classic_grafport *qd)
{
	m->qd = qd;
}

void classic_mirror_before_screen(struct classic_mirror *m, int screen)
{
	const struct classic_carbon *c = m->carbon;

	if (screen && m->screen_before)
		m->screen_before();
	if (m->dialog_font_before)
		m->dialog_font_before();
	if (classic_alias_count)
		classic_alias_before();
	if (m->mem->zone)  /* the flag bytes the 68k stored into master pointers are the zone's now; the host sees plain addresses */
		classic_zone_absorb(m->mem->zone);
	int16_t map = classic_LMGetCurMap(m->lm);
	uint8_t load = classic_LMGetResLoad(m->lm);
	uint32_t zone = classic_LMGetTheZone(m->lm);
	int16_t mem_err = classic_LMGetMemErr(m->lm), res_err = classic_LMGetResErr(m->lm);

	if (mem_err != m->mem_err)
		c->set_mem_error(c->ctx, mem_err);
	if (res_err != m->res_err)
		c->set_res_error(c->ctx, res_err);
	if (map != m->cur_map)
		c->use_res_file(c->ctx, map);
	if (load != m->res_load)
		c->set_res_load(c->ctx, load != 0);
	if (zone != m->the_zone)
		m->mem->the_zone = zone;
	m->mem_err = mem_err;
	m->res_err = res_err;
	m->cur_map = map;
	m->res_load = load;
	m->the_zone = zone;
	if (m->qd)
		classic_grafport_before(m->qd);
}

void classic_mirror_before(struct classic_mirror *m)
{
	classic_mirror_before_screen(m, 1);
}

/* A value low memory holds that differs from the baseline `before` left was stored by the 68k during the call (a callback
   Carbon ran that stored it directly): it is pushed to Carbon, not overwritten by Carbon's. */
void classic_mirror_after_screen(struct classic_mirror *m, int screen)
{
	if (screen && m->screen_after)
		m->screen_after();
	const struct classic_carbon *c = m->carbon;
	int16_t map = classic_LMGetCurMap(m->lm);
	uint8_t load = classic_LMGetResLoad(m->lm);
	uint32_t zone = classic_LMGetTheZone(m->lm);
	int16_t mem_err = classic_LMGetMemErr(m->lm), res_err = classic_LMGetResErr(m->lm);

	if (map != m->cur_map) {
		c->use_res_file(c->ctx, map);
		m->cur_map = map;
	} else {
		m->cur_map = c->cur_res_file(c->ctx);
		classic_LMSetCurMap(m->lm, m->cur_map);
	}
	if (load != m->res_load) {
		c->set_res_load(c->ctx, load != 0);
		m->res_load = load;
	} else {
		pull_res_load(m);
	}
	if (zone != m->the_zone) {
		m->mem->the_zone = zone;
		m->the_zone = zone;
	} else {
		m->the_zone = m->mem->the_zone;
		classic_LMSetTheZone(m->lm, m->the_zone);
	}
	if (mem_err != m->mem_err) {
		c->set_mem_error(c->ctx, mem_err);
		m->mem_err = mem_err;
	} else {
		m->mem_err = c->mem_error(c->ctx);
		classic_LMSetMemErr(m->lm, m->mem_err);
	}
	if (res_err != m->res_err) {
		c->set_res_error(c->ctx, res_err);
		m->res_err = res_err;
	} else {
		m->res_err = c->res_error(c->ctx);
		classic_LMSetResErr(m->lm, m->res_err);
	}
	if (m->qd)
		classic_grafport_after(m->qd);
	/* the records of the windows in the application's storage follow Darling's windows (classic_windows.h); after the port's bottleneck
	   procedures are the program's again (classic_grafport_after), so that its grafProcs holds what the program stored there */
	if (classic_alias_count)
		classic_alias_sync();
	if (m->mem->zone)  /* the 68k sees its master pointers with their flag bytes again */
		classic_zone_publish(m->mem->zone);
}

void classic_mirror_after(struct classic_mirror *m)
{
	classic_mirror_after_screen(m, 1);
}
