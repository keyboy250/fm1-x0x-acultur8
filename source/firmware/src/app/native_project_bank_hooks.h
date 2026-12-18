#pragma once
static void npb_begin(void),npb_loaded(int),npb_finish(int);
static int npb_prepare(unsigned,uint8_t *),npb_commit(uint8_t *),npb_planned(void),npb_load(const void *,uint8_t *);
#define X0X_PROJECT_BANK_BEGIN() npb_begin()
#define X0X_PROJECT_BANK_LOAD_FINISH(rc) npb_loaded(rc)
#define X0X_PROJECT_BANK_COMMIT(p) npb_commit(p)
#define X0X_PROJECT_BANK_PLANNED() npb_planned()
#define X0X_BROWSER_PROJECT_BANK_PREPARE(f,p) npb_prepare(f,p)
#define X0X_BROWSER_PROJECT_BANK_FINISH(rc) npb_finish(rc)
#define X0X_WIDER_PROJECT_BANK_LOAD(r,p) npb_load(r,p)
