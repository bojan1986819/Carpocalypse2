#ifndef C2_VITA_HELPER_H
#define C2_VITA_HELPER_H
/* The third core: a few jobs, done in order, that only compute (no GL, no allocation, no writes to anything the
 * main thread reads before C2VitaHelperWait). Only the main thread gives out jobs and waits for them. */
int C2VitaHelperRun(void (*pFn)(void)); /* the job's number; 0: no helper, or too many jobs: do it yourself */
void C2VitaHelperWait(int pJob);        /* returns once that job is done; 0 or waited for before: at once */
void C2VitaHelperWaitAll(void);         /* main thread: join every outstanding job */
int C2VitaHelperIsWorker(void);
extern unsigned long long C2VitaHelperWaitNS, C2VitaHelperBusyNS; /* benchmark */
#endif
