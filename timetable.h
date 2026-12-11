#ifndef TIMETABLE_H
#define TIMETABLE_H

#define DAYS  6
#define SLOTS 10

#define SUBJECT_COUNT 150
#define TEACHER_COUNT 100
#define ROOM_COUNT    60
#define BATCH_COUNT   60

/* ─────────────────────────────────────────────────────────
   DSA: Bitmask arrays for O(1) slot-availability queries.
   Each element is a bitmask over slots (bits 0–SLOTS-1).
   Bit s of roomBusy[d][r]    = 1  →  room r is booked in slot s on day d.
   Bit s of teacherBusy[d][t] = 1  →  teacher t is busy in slot s on day d.
   Bit s of batchBusy[d][b]   = 1  →  batch b has a class in slot s on day d.
───────────────────────────────────────────────────────── */
extern unsigned int roomBusy   [DAYS][ROOM_COUNT];
extern unsigned int teacherBusy[DAYS][TEACHER_COUNT];
extern unsigned int batchBusy  [DAYS][BATCH_COUNT];

typedef struct {
    char code[15];
    char name[64];
} Subject;

typedef struct {
    char id[15];
    char name[64];
} Teacher;

typedef struct {
    char id[15];
    char type[64];   /* "Classroom", "Lab (AI & Data Science)", "Lecture Theatre" */
} Room;

typedef struct {
    char id[20];
    char name[64];
} Batch;

typedef struct {
    int subjectIndex;
    int teacherIndex;
    int roomIndex;
    int batchIndex;
    int isEmpty;                 /* 1 = empty slot, 0 = occupied */
    int isCancelled;             /* 1 = cancelled, 0 = active */
    char cancelReason[80];       /* Reason for cancellation */
    int substituteTeacherIndex;  /* -1 if none, or teacherIndex */
    char substituteNote[80];     /* Topic/Instructions from faculty */
} ClassSlot;

extern int activeSubjectCount;
extern int activeTeacherCount;
extern int activeRoomCount;
extern int activeBatchCount;

extern Subject subjects[SUBJECT_COUNT];
extern Teacher teachers[TEACHER_COUNT];
extern Room rooms[ROOM_COUNT];
extern Batch batches[BATCH_COUNT];

extern ClassSlot timetable[DAYS][SLOTS];
extern const char *dayNames[DAYS];
extern const char *slotTimes[SLOTS];

/* Core timetable operations */
void initTimetable(void);
void placeClass(int day, int slot, int subjIdx, int teachIdx, int roomIdx, int batchIdx);
void placeSampleClasses(void);
void printTimetable(void);
void printLegend(void);

/* Dynamic Operations & Faculty Actions */
int  removeClass(int day, int slot);
void cancelClass(int day, int slot, const char *reason);
void assignSubstitute(int day, int slot, int subTeacherIdx, const char *note);
void restoreClass(int day, int slot);
void autoGenerateSchedule(void);
void exportTimetableToFile(const char *filename);

/* DSA Availability API (O(1) bitmask check) */
int  isSlotBooked(int day, int slot, int roomIdx, int teachIdx, int batchIdx);
void printAvailability(void);

#endif
