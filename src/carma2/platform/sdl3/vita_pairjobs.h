#ifndef C2_VITA_PAIRJOBS_H
#define C2_VITA_PAIRJOBS_H
/* C2_TEST_PAIRJOBS=1: while the main thread tests an object against the track, the third core finds out which of the
 * objects beside it do not touch it at all (most of them). See vita_pairjobs.c. */
struct tPhysics_object;
extern int C2VitaPairJobs;                 /* 0 off, 1 on, 2 on and every answer checked (C2_TEST_PAIRJOBS=2) */
void C2VitaPairTick(int pRunning);         /* main thread: the collisions of a physics step begin / are done */
void C2VitaPairBegin(void);                /* a new list */
void C2VitaPairAdd(struct tPhysics_object* pObject1, struct tPhysics_object* pObject2);
int C2VitaPairIsClear(struct tPhysics_object* pObject2); /* 1: no contact for certain; 0: the caller has to test it */
void C2VitaPairEnd(void);                  /* before anything moves: nobody reads the objects afterwards */
void C2VitaPairWrong(void);
#endif
