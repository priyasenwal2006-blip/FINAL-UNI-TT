/* ========================================================================== */
/* Project: University Timetable Planner (UniPlan)                            */
/* Language: C (Standard C99)                                                 */
/* Author: Student Timetable Development Team                                 */
/* Description: Complete University Schedule Management Engine in C.          */
/*              Supports:                                                     */
/*              - 12 Classrooms (CR-1 to CR-12)                               */
/*              - 6 Specialized Labs (Lab-1 to Lab-6)                         */
/*              - 3 Lecture Theatres (LT-1 to LT-3)                           */
/*              - O(1) Bitmask Clash Detection for Rooms, Faculty & Batches   */
/*              - Teacher Class Cancellation with Reason Tracking             */
/*              - Substitute Faculty Assignment                               */
/*              - Auto-Scheduler Constraint Solver                            */
/*              - Export to Human-Readable 'timetable.txt'                    */
/* ========================================================================== */

#include <stdio.h>
#include <stdlib.h>
#include <string.h>

#define DAYS          6
#define SLOTS         4

#define SUBJECT_COUNT 8
#define TEACHER_COUNT 8
#define ROOM_COUNT    21
#define BATCH_COUNT   4

/* ─────────────────────────────────────────────────────────
   DATA STRUCTURES
───────────────────────────────────────────────────────── */
typedef struct {
    char code[10];
    char name[40];
} Subject;

typedef struct {
    char id[10];
    char name[40];
} Teacher;

typedef struct {
    char id[10];
    char type[40];   /* "Classroom", "Lab (AI & Data Science)", "Lecture Theatre" */
} Room;

typedef struct {
    char id[15];
    char name[40];
} Batch;

typedef struct {
    int subjectIndex;
    int teacherIndex;
    int roomIndex;
    int batchIndex;
    int isEmpty;                 /* 1 = empty slot, 0 = occupied */
    int isCancelled;             /* 1 = cancelled, 0 = active */
    char cancelReason[60];       /* Reason for cancellation */
    int substituteTeacherIndex;  /* -1 if none, or teacherIndex */
    char substituteNote[60];     /* Topic/Instructions from faculty */
} ClassSlot;

/* ─────────────────────────────────────────────────────────
   GLOBAL DATABASE
───────────────────────────────────────────────────────── */
const char *dayNames[DAYS] = {"Mon", "Tue", "Wed", "Thu", "Fri", "Sat"};
const char *slotTimes[SLOTS] = {
    "09:00 - 10:00 AM",
    "10:00 - 11:00 AM",
    "11:00 - 12:00 PM",
    "12:00 - 01:00 PM"
};

Subject subjects[SUBJECT_COUNT] = {
    {"CS501", "Database Management Systems"},
    {"CS502", "Computer Networks"},
    {"CS503", "Design & Analysis of Algorithms"},
    {"CS504", "Software Engineering"},
    {"CS505", "Theory of Computation"},
    {"CS506", "Cyber Security & Forensics"},
    {"CS511", "DBMS Hands-on Lab"},
    {"CS512", "Network Programming Lab"}
};

Teacher teachers[TEACHER_COUNT] = {
    {"T01", "Ms. Shiwani Bhaskar"},
    {"T02", "Mrs. Meenakshi Sharma"},
    {"T03", "Dr. K.C Purohit"},
    {"T04", "Dr. Rajiv Sharma"},
    {"T05", "Prof. Ananya Sen"},
    {"T06", "Dr. Vivek Verma"},
    {"T07", "Er. Pooja Gupta"},
    {"T08", "Dr. N. K. Mishra"}
};

/* 21 Total Venues: CR-1..12, Lab-1..6, LT-1..3 */
Room rooms[ROOM_COUNT] = {
    /* Classrooms CR-1 to CR-12 */
    {"CR-1",  "Classroom"},
    {"CR-2",  "Classroom"},
    {"CR-3",  "Classroom"},
    {"CR-4",  "Classroom"},
    {"CR-5",  "Classroom"},
    {"CR-6",  "Classroom"},
    {"CR-7",  "Classroom"},
    {"CR-8",  "Classroom"},
    {"CR-9",  "Classroom"},
    {"CR-10", "Classroom"},
    {"CR-11", "Classroom"},
    {"CR-12", "Classroom"},

    /* 6 Specialized Labs: Lab-1 to Lab-6 */
    {"Lab-1", "Lab (AI & Data Science)"},
    {"Lab-2", "Lab (Operating Systems)"},
    {"Lab-3", "Lab (Networks & Cyber)"},
    {"Lab-4", "Lab (Database Systems)"},
    {"Lab-5", "Lab (Software Eng)"},
    {"Lab-6", "Lab (Hardware & IoT)"},

    /* 3 Lecture Theatres: LT-1 to LT-3 */
    {"LT-1",  "Lecture Theatre"},
    {"LT-2",  "Lecture Theatre"},
    {"LT-3",  "Lecture Theatre"}
};

Batch batches[BATCH_COUNT] = {
    {"CSE-3A",    "B.Tech CSE Sem 3 - Sec A"},
    {"CSE-3B",    "B.Tech CSE Sem 3 - Sec B"},
    {"BCA-CYBER", "BCA Sem 3 - Sec Cyber"},
    {"IT-3A",     "B.Tech IT Sem 3 - Sec A"}
};

/* ─────────────────────────────────────────────────────────
   DSA: Bitmask Arrays for O(1) Availability & Clash Queries
───────────────────────────────────────────────────────── */
unsigned int roomBusy   [DAYS][ROOM_COUNT];
unsigned int teacherBusy[DAYS][TEACHER_COUNT];
unsigned int batchBusy  [DAYS][BATCH_COUNT];

ClassSlot timetable[DAYS][SLOTS];

/* ─────────────────────────────────────────────────────────
   FUNCTION DECLARATIONS
───────────────────────────────────────────────────────── */
void initTimetable(void);
void placeClass(int day, int slot, int subjIdx, int teachIdx, int roomIdx, int batchIdx);
int  isSlotBooked(int day, int slot, int roomIdx, int teachIdx, int batchIdx);
int  removeClass(int day, int slot);
void cancelClass(int day, int slot, const char *reason);
void assignSubstitute(int day, int slot, int subTeacherIdx, const char *note);
void restoreClass(int day, int slot);

void placeSampleClasses(void);
void printTimetable(void);
void printAvailability(void);
void printLegend(void);
void autoGenerateSchedule(void);
void exportTimetableToFile(const char *filename);

/* Interactive Handlers */
void handleAddClassInteractive(void);
void handleCancelClassInteractive(void);
void handleAssignSubstituteInteractive(void);
void handleRestoreClassInteractive(void);
void clearInputBuffer(void);

/* ─────────────────────────────────────────────────────────
   CORE IMPLEMENTATION
───────────────────────────────────────────────────────── */
void clearInputBuffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

void initTimetable(void) {
    int d, s;
    for (d = 0; d < DAYS; d++) {
        for (s = 0; s < SLOTS; s++) {
            timetable[d][s].isEmpty = 1;
            timetable[d][s].isCancelled = 0;
            timetable[d][s].cancelReason[0] = '\0';
            timetable[d][s].substituteTeacherIndex = -1;
            timetable[d][s].substituteNote[0] = '\0';
        }
        memset(roomBusy[d],    0, sizeof(roomBusy[d]));
        memset(teacherBusy[d], 0, sizeof(teacherBusy[d]));
        memset(batchBusy[d],   0, sizeof(batchBusy[d]));
    }
}

void placeClass(int day, int slot, int subjIdx, int teachIdx, int roomIdx, int batchIdx) {
    timetable[day][slot].subjectIndex = subjIdx;
    timetable[day][slot].teacherIndex = teachIdx;
    timetable[day][slot].roomIndex    = roomIdx;
    timetable[day][slot].batchIndex   = batchIdx;
    timetable[day][slot].isEmpty      = 0;
    timetable[day][slot].isCancelled  = 0;
    timetable[day][slot].cancelReason[0] = '\0';
    timetable[day][slot].substituteTeacherIndex = -1;
    timetable[day][slot].substituteNote[0] = '\0';

    /* O(1) Bitmask Registration */
    roomBusy[day][roomIdx]     |= (1u << slot);
    teacherBusy[day][teachIdx] |= (1u << slot);
    batchBusy[day][batchIdx]   |= (1u << slot);
}

int isSlotBooked(int day, int slot, int roomIdx, int teachIdx, int batchIdx) {
    unsigned int mask = (1u << slot);
    return (roomBusy[day][roomIdx]     & mask) ||
           (teacherBusy[day][teachIdx] & mask) ||
           (batchBusy[day][batchIdx]   & mask);
}

int removeClass(int day, int slot) {
    if (day < 0 || day >= DAYS || slot < 0 || slot >= SLOTS) return 0;
    if (timetable[day][slot].isEmpty) return 0;

    int r = timetable[day][slot].roomIndex;
    int t = timetable[day][slot].teacherIndex;
    int b = timetable[day][slot].batchIndex;

    unsigned int unmask = ~(1u << slot);
    roomBusy[day][r]    &= unmask;
    teacherBusy[day][t] &= unmask;
    batchBusy[day][b]   &= unmask;

    timetable[day][slot].isEmpty = 1;
    timetable[day][slot].isCancelled = 0;
    timetable[day][slot].substituteTeacherIndex = -1;
    return 1;
}

void cancelClass(int day, int slot, const char *reason) {
    if (day < 0 || day >= DAYS || slot < 0 || slot >= SLOTS) return;
    if (timetable[day][slot].isEmpty) return;

    timetable[day][slot].isCancelled = 1;
    if (reason && strlen(reason) > 0) {
        strncpy(timetable[day][slot].cancelReason, reason, sizeof(timetable[day][slot].cancelReason) - 1);
        timetable[day][slot].cancelReason[sizeof(timetable[day][slot].cancelReason) - 1] = '\0';
    } else {
        strcpy(timetable[day][slot].cancelReason, "Faculty Medical Leave");
    }
}

void assignSubstitute(int day, int slot, int subTeacherIdx, const char *note) {
    if (day < 0 || day >= DAYS || slot < 0 || slot >= SLOTS) return;
    if (timetable[day][slot].isEmpty) return;

    timetable[day][slot].substituteTeacherIndex = subTeacherIdx;
    timetable[day][slot].isCancelled = 0; /* Clear cancellation if reassigning */

    if (note && strlen(note) > 0) {
        strncpy(timetable[day][slot].substituteNote, note, sizeof(timetable[day][slot].substituteNote) - 1);
        timetable[day][slot].substituteNote[sizeof(timetable[day][slot].substituteNote) - 1] = '\0';
    } else {
        strcpy(timetable[day][slot].substituteNote, "Covering scheduled lecture");
    }
}

void restoreClass(int day, int slot) {
    if (day < 0 || day >= DAYS || slot < 0 || slot >= SLOTS) return;
    if (timetable[day][slot].isEmpty) return;

    timetable[day][slot].isCancelled = 0;
    timetable[day][slot].cancelReason[0] = '\0';
    timetable[day][slot].substituteTeacherIndex = -1;
    timetable[day][slot].substituteNote[0] = '\0';
}

void placeSampleClasses(void) {
    /* Monday */
    placeClass(0, 0, 0, 0, 0, 0);  /* Mon, P1: CS501 in CR-1  by Ms. Shiwani */
    placeClass(0, 1, 1, 1, 1, 0);  /* Mon, P2: CS502 in CR-2  by Mrs. Meenakshi */
    placeClass(0, 2, 2, 5, 2, 0);  /* Mon, P3: CS503 in CR-3  by Dr. Vivek */
    placeClass(0, 3, 3, 6, 3, 0);  /* Mon, P4: CS504 in CR-4  by Er. Pooja */

    /* Tuesday */
    placeClass(1, 0, 2, 5, 2, 0);  /* Tue, P1: CS503 in CR-3  by Dr. Vivek */
    placeClass(1, 1, 4, 7, 4, 0);  /* Tue, P2: CS505 in CR-5  by Dr. Mishra */
    placeClass(1, 2, 0, 3, 0, 0);  /* Tue, P3: CS501 in CR-1  by Dr. Rajiv */
    placeClass(1, 3, 7, 4, 13, 0); /* Tue, P4: CS512 in Lab-2 by Prof. Ananya */

    /* Wednesday */
    placeClass(2, 0, 1, 4, 1, 0);  /* Wed, P1: CS502 in CR-2  by Prof. Ananya */
    placeClass(2, 1, 3, 6, 3, 0);  /* Wed, P2: CS504 in CR-4  by Er. Pooja */
    placeClass(2, 2, 4, 7, 4, 0);  /* Wed, P3: CS505 in CR-5  by Dr. Mishra */
    placeClass(2, 3, 5, 1, 18, 0); /* Wed, P4: CS506 in LT-1  by Mrs. Meenakshi */

    /* Thursday */
    placeClass(3, 0, 2, 5, 2, 0);  /* Thu, P1: CS503 in CR-3  by Dr. Vivek */
    placeClass(3, 1, 0, 3, 0, 0);  /* Thu, P2: CS501 in CR-1  by Dr. Rajiv */
    placeClass(3, 2, 1, 4, 1, 0);  /* Thu, P3: CS502 in CR-2  by Prof. Ananya */
    placeClass(3, 3, 6, 3, 12, 0); /* Thu, P4: CS511 in Lab-1 by Dr. Rajiv */

    /* Friday */
    placeClass(4, 0, 4, 7, 4, 0);  /* Fri, P1: CS505 in CR-5  by Dr. Mishra */
    placeClass(4, 1, 3, 6, 3, 0);  /* Fri, P2: CS504 in CR-4  by Er. Pooja */
    placeClass(4, 2, 5, 1, 19, 0); /* Fri, P3: CS506 in LT-2  by Mrs. Meenakshi */
    placeClass(4, 3, 7, 4, 14, 0); /* Fri, P4: CS512 in Lab-3 by Prof. Ananya */

    /* Saturday */
    placeClass(5, 0, 0, 0, 5, 0);  /* Sat, P1: CS501 in CR-6  by Ms. Shiwani */
    placeClass(5, 1, 5, 2, 20, 0); /* Sat, P2: CS506 in LT-3  by Dr. Purohit */
}

/* ─────────────────────────────────────────────────────────
   DISPLAY TIMETABLE GRID
───────────────────────────────────────────────────────── */
void printTimetable(void) {
    int d, s;
    int hasCancelled = 0;
    int hasSubstitute = 0;

    printf("\n========================================================================================\n");
    printf("                       🎓 UNIVERSITY TIMETABLE PLANNER (CSE-3A)                        \n");
    printf("========================================================================================\n\n");

    printf("%-8s", "Slot");
    for (d = 0; d < DAYS; d++) {
        printf("%-13s", dayNames[d]);
    }
    printf("\n----------------------------------------------------------------------------------------\n");

    for (s = 0; s < SLOTS; s++) {
        printf("P%-7d", s + 1);
        for (d = 0; d < DAYS; d++) {
            ClassSlot *cs = &timetable[d][s];
            if (cs->isEmpty) {
                printf("%-13s", "---");
            } else if (cs->isCancelled) {
                printf("%-13s", "[CANCELLED]");
                hasCancelled = 1;
            } else if (cs->substituteTeacherIndex >= 0) {
                char buf[16];
                snprintf(buf, sizeof(buf), "%s*", subjects[cs->subjectIndex].code);
                printf("%-13s", buf);
                hasSubstitute = 1;
            } else {
                char buf[16];
                snprintf(buf, sizeof(buf), "%s(%s)", subjects[cs->subjectIndex].code, rooms[cs->roomIndex].id);
                printf("%-13s", buf);
            }
        }
        printf("\n");
        printf("        ");
        for (d = 0; d < DAYS; d++) {
            ClassSlot *cs = &timetable[d][s];
            if (cs->isEmpty) {
                printf("%-13s", "");
            } else if (cs->isCancelled) {
                printf("%-13s", "Leave");
            } else if (cs->substituteTeacherIndex >= 0) {
                char subBuf[16];
                snprintf(subBuf, sizeof(subBuf), "Sub:%s", teachers[cs->substituteTeacherIndex].id);
                printf("%-13s", subBuf);
            } else {
                printf("%-13s", rooms[cs->roomIndex].id);
            }
        }
        printf("\n\n");
    }

    printf("========================================================================================\n");

    /* Live Notices & Alerts Section */
    if (hasCancelled || hasSubstitute) {
        printf("\n🚨 LIVE NOTIFICATIONS & NOTICES FOR STUDENTS:\n");
        for (d = 0; d < DAYS; d++) {
            for (s = 0; s < SLOTS; s++) {
                ClassSlot *cs = &timetable[d][s];
                if (!cs->isEmpty && cs->isCancelled) {
                    printf("  ❌ [CLASS CANCELLED] %s (%s) on %s Period %d in %s. Reason: %s\n",
                           subjects[cs->subjectIndex].code, subjects[cs->subjectIndex].name,
                           dayNames[d], s + 1, rooms[cs->roomIndex].id, cs->cancelReason);
                } else if (!cs->isEmpty && cs->substituteTeacherIndex >= 0) {
                    printf("  🔄 [SUBSTITUTE FACULTY] %s (%s) on %s Period %d will be conducted by %s (%s). Note: %s\n",
                           subjects[cs->subjectIndex].code, subjects[cs->subjectIndex].name,
                           dayNames[d], s + 1,
                           teachers[cs->substituteTeacherIndex].name, teachers[cs->substituteTeacherIndex].id,
                           cs->substituteNote);
                }
            }
        }
        printf("----------------------------------------------------------------------------------------\n");
    }
}

/* ─────────────────────────────────────────────────────────
   RESOURCE AVAILABILITY MATRIX
───────────────────────────────────────────────────────── */
void printAvailability(void) {
    int d, s, r, t;

    printf("\n================ ROOM AVAILABILITY (O(1) BITMASK) ================\n");
    for (r = 0; r < ROOM_COUNT; r++) {
        /* Print selective rooms for clean display */
        if (r > 6 && r < 12) continue; /* Show CR-1..6, Labs, LTs */
        printf("\n  Venue: %s [%s]\n", rooms[r].id, rooms[r].type);
        printf("  %-12s", "Slot\\Day");
        for (d = 0; d < DAYS; d++) printf("%-10s", dayNames[d]);
        printf("\n");
        for (s = 0; s < SLOTS; s++) {
            printf("  P%-10d", s + 1);
            for (d = 0; d < DAYS; d++) {
                unsigned int booked = roomBusy[d][r] & (1u << s);
                printf("%-10s", booked ? "BOOKED" : "FREE");
            }
            printf("\n");
        }
    }

    printf("\n================ FACULTY AVAILABILITY (O(1) BITMASK) ================\n");
    for (t = 0; t < TEACHER_COUNT; t++) {
        printf("\n  Faculty: %s (%s)\n", teachers[t].name, teachers[t].id);
        printf("  %-12s", "Slot\\Day");
        for (d = 0; d < DAYS; d++) printf("%-10s", dayNames[d]);
        printf("\n");
        for (s = 0; s < SLOTS; s++) {
            printf("  P%-10d", s + 1);
            for (d = 0; d < DAYS; d++) {
                unsigned int booked = teacherBusy[d][t] & (1u << s);
                printf("%-10s", booked ? "BUSY" : "FREE");
            }
            printf("\n");
        }
    }
}

/* ─────────────────────────────────────────────────────────
   LEGEND & VENUE MASTER
───────────────────────────────────────────────────────── */
void printLegend(void) {
    int i;

    printf("\n======================== SUBJECT MASTER ========================\n");
    for (i = 0; i < SUBJECT_COUNT; i++) {
        printf("  %-8s : %s\n", subjects[i].code, subjects[i].name);
    }

    printf("\n======================== FACULTY MASTER ========================\n");
    for (i = 0; i < TEACHER_COUNT; i++) {
        printf("  %-8s : %s\n", teachers[i].id, teachers[i].name);
    }

    printf("\n================= ROOM & VENUE MASTER (21 TOTAL) =================\n");
    printf("  [Classrooms (12 Total)]:\n");
    for (i = 0; i < 12; i++) {
        printf("    %-6s (%s)%s", rooms[i].id, rooms[i].type, (i % 3 == 2) ? "\n" : "  |  ");
    }
    printf("\n  [Specialized Labs (6 Total)]:\n");
    for (i = 12; i < 18; i++) {
        printf("    %-6s : %s\n", rooms[i].id, rooms[i].type);
    }
    printf("  [Lecture Theatres (3 Total)]:\n");
    for (i = 18; i < 21; i++) {
        printf("    %-6s : %s\n", rooms[i].id, rooms[i].type);
    }
}

/* ─────────────────────────────────────────────────────────
   AUTO-GENERATE BALANCED TIMETABLE
───────────────────────────────────────────────────────── */
void autoGenerateSchedule(void) {
    initTimetable();

    /* Diverse academic requirements featuring Classrooms, Labs, and LTs */
    int reqSubj[]  = {0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3, 4, 5, 6, 7, 0, 1, 2, 3};
    int reqTeach[] = {0, 1, 5, 6, 7, 1, 3, 4, 0, 1, 5, 6, 7, 2, 3, 4, 0, 1, 5, 6};
    int reqRoom[]  = {0, 1, 2, 3, 4, 18, 12, 13, 0, 1, 2, 3, 4, 19, 14, 15, 5, 6, 7, 16};
    int totalReq = sizeof(reqSubj) / sizeof(reqSubj[0]);

    int placed = 0;
    int i, d, s;

    for (i = 0; i < totalReq; i++) {
        int scheduled = 0;
        for (d = 0; d < DAYS; d++) {
            for (s = 0; s < SLOTS; s++) {
                if (timetable[d][s].isEmpty && !isSlotBooked(d, s, reqRoom[i], reqTeach[i], 0)) {
                    placeClass(d, s, reqSubj[i], reqTeach[i], reqRoom[i], 0);
                    placed++;
                    scheduled = 1;
                    break;
                }
            }
            if (scheduled) break;
        }
    }

    printf("\n[AUTO-SCHEDULER] Successfully generated & scheduled %d sessions across CRs, Labs, and LTs with 0 clashes!\n", placed);
}

/* ─────────────────────────────────────────────────────────
   EXPORT TIMETABLE TO FILE
───────────────────────────────────────────────────────── */
void exportTimetableToFile(const char *filename) {
    FILE *fp = fopen(filename, "w");
    if (!fp) {
        printf("[ERROR] Failed to open %s for export!\n", filename);
        return;
    }

    int d, s, i;
    fprintf(fp, "========================================================================================\n");
    fprintf(fp, "                             OFFICIAL UNIVERSITY TIMETABLE                              \n");
    fprintf(fp, "========================================================================================\n\n");

    fprintf(fp, "%-8s", "Slot");
    for (d = 0; d < DAYS; d++) fprintf(fp, "%-13s", dayNames[d]);
    fprintf(fp, "\n----------------------------------------------------------------------------------------\n");

    for (s = 0; s < SLOTS; s++) {
        fprintf(fp, "P%-7d", s + 1);
        for (d = 0; d < DAYS; d++) {
            ClassSlot *cs = &timetable[d][s];
            if (cs->isEmpty) {
                fprintf(fp, "%-13s", "---");
            } else if (cs->isCancelled) {
                fprintf(fp, "%-13s", "[CANCELLED]");
            } else if (cs->substituteTeacherIndex >= 0) {
                char buf[16];
                snprintf(buf, sizeof(buf), "%s*", subjects[cs->subjectIndex].code);
                fprintf(fp, "%-13s", buf);
            } else {
                char buf[16];
                snprintf(buf, sizeof(buf), "%s(%s)", subjects[cs->subjectIndex].code, rooms[cs->roomIndex].id);
                fprintf(fp, "%-13s", buf);
            }
        }
        fprintf(fp, "\n");
    }

    fprintf(fp, "\n----------------------------------------------------------------------------------------\n");
    fprintf(fp, "ACTIVE NOTIFICATIONS & SUBSTITUTE DETAILS:\n");
    for (d = 0; d < DAYS; d++) {
        for (s = 0; s < SLOTS; s++) {
            ClassSlot *cs = &timetable[d][s];
            if (!cs->isEmpty && cs->isCancelled) {
                fprintf(fp, "  * CANCELLED: %s on %s Period %d (%s). Reason: %s\n",
                        subjects[cs->subjectIndex].code, dayNames[d], s + 1, rooms[cs->roomIndex].id, cs->cancelReason);
            } else if (!cs->isEmpty && cs->substituteTeacherIndex >= 0) {
                fprintf(fp, "  * SUBSTITUTE: %s on %s Period %d taken by %s (covering for %s)\n",
                        subjects[cs->subjectIndex].code, dayNames[d], s + 1,
                        teachers[cs->substituteTeacherIndex].name, teachers[cs->teacherIndex].name);
            }
        }
    }

    fprintf(fp, "\n----------------------------------------------------------------------------------------\n");
    fprintf(fp, "VENUE LEGEND (CR: Classroom, Lab: Computer Lab, LT: Lecture Theatre):\n");
    for (i = 0; i < ROOM_COUNT; i++) {
        fprintf(fp, "  %-8s : %s\n", rooms[i].id, rooms[i].type);
    }

    fclose(fp);
    printf("\n[SUCCESS] Timetable successfully exported to file '%s'!\n", filename);
}

/* ─────────────────────────────────────────────────────────
   INTERACTIVE HANDLERS (Add, Cancel, Substitute, Restore)
───────────────────────────────────────────────────────── */
void handleAddClassInteractive(void) {
    int day, slot, subj, teach, room;

    printf("\n--- Schedule / Add a Class Dynamically ---\n");
    printf("Days: 0=Mon, 1=Tue, 2=Wed, 3=Thu, 4=Fri, 5=Sat\n");
    printf("Enter Day [0-5]: ");
    if (scanf("%d", &day) != 1 || day < 0 || day >= DAYS) {
        printf("[ERROR] Invalid day.\n");
        clearInputBuffer();
        return;
    }

    printf("Slots: 0=P1 (9-10), 1=P2 (10-11), 2=P3 (11-12), 3=P4 (12-1)\n");
    printf("Enter Slot [0-3]: ");
    if (scanf("%d", &slot) != 1 || slot < 0 || slot >= SLOTS) {
        printf("[ERROR] Invalid slot.\n");
        clearInputBuffer();
        return;
    }

    printf("\nSubjects Available:\n");
    for (int i = 0; i < SUBJECT_COUNT; i++) {
        printf("  %d: %s (%s)\n", i, subjects[i].code, subjects[i].name);
    }
    printf("Enter Subject [0-%d]: ", SUBJECT_COUNT - 1);
    if (scanf("%d", &subj) != 1 || subj < 0 || subj >= SUBJECT_COUNT) {
        printf("[ERROR] Invalid subject.\n");
        clearInputBuffer();
        return;
    }

    printf("\nFaculty Members:\n");
    for (int i = 0; i < TEACHER_COUNT; i++) {
        printf("  %d: %s (%s)\n", i, teachers[i].id, teachers[i].name);
    }
    printf("Enter Faculty [0-%d]: ", TEACHER_COUNT - 1);
    if (scanf("%d", &teach) != 1 || teach < 0 || teach >= TEACHER_COUNT) {
        printf("[ERROR] Invalid faculty.\n");
        clearInputBuffer();
        return;
    }

    printf("\nAvailable Rooms:\n");
    printf("  0 to 11 : CR-1 to CR-12 (Classrooms)\n");
    printf("  12 to 17: Lab-1 to Lab-6 (Specialized Labs)\n");
    printf("  18 to 20: LT-1 to LT-3 (Lecture Theatres)\n");
    printf("Enter Room Index [0-20]: ");
    if (scanf("%d", &room) != 1 || room < 0 || room >= ROOM_COUNT) {
        printf("[ERROR] Invalid room.\n");
        clearInputBuffer();
        return;
    }

    /* O(1) Clash Verification */
    if (!timetable[day][slot].isEmpty) {
        printf("\n[CLASH] Slot %d on %s is already occupied by %s!\n",
               slot + 1, dayNames[day], subjects[timetable[day][slot].subjectIndex].code);
        return;
    }

    if (isSlotBooked(day, slot, room, teach, 0)) {
        printf("\n[CLASH DETECTED] Room (%s) or Teacher (%s) is already busy at this time!\n",
               rooms[room].id, teachers[teach].name);
        return;
    }

    placeClass(day, slot, subj, teach, room, 0);
    printf("\n[SUCCESS] %s scheduled on %s Period %d in %s by %s!\n",
           subjects[subj].code, dayNames[day], slot + 1, rooms[room].id, teachers[teach].name);
}

void handleCancelClassInteractive(void) {
    int day, slot;
    char reason[60];

    printf("\n--- Faculty Action: Cancel a Class ---\n");
    printf("Enter Day [0=Mon, 1=Tue, 2=Wed, 3=Thu, 4=Fri, 5=Sat]: ");
    if (scanf("%d", &day) != 1 || day < 0 || day >= DAYS) {
        printf("[ERROR] Invalid day.\n");
        clearInputBuffer();
        return;
    }

    printf("Enter Slot [0=P1, 1=P2, 2=P3, 3=P4]: ");
    if (scanf("%d", &slot) != 1 || slot < 0 || slot >= SLOTS) {
        printf("[ERROR] Invalid slot.\n");
        clearInputBuffer();
        return;
    }

    if (timetable[day][slot].isEmpty) {
        printf("[INFO] There is no class scheduled in this slot to cancel.\n");
        return;
    }

    clearInputBuffer();
    printf("Enter Reason for Cancellation (e.g. Faculty Medical Leave / Emergency): ");
    if (fgets(reason, sizeof(reason), stdin) != NULL) {
        reason[strcspn(reason, "\r\n")] = '\0';
    }

    cancelClass(day, slot, reason);
    printf("\n[SUCCESS] Class %s on %s Period %d has been marked CANCELLED.\n",
           subjects[timetable[day][slot].subjectIndex].code, dayNames[day], slot + 1);
    printf("Notification alert broadcasted to students with reason: '%s'\n", timetable[day][slot].cancelReason);
}

void handleAssignSubstituteInteractive(void) {
    int day, slot, subIdx;
    char note[60];

    printf("\n--- Faculty Action: Assign Substitute Teacher ---\n");
    printf("Enter Day [0=Mon, 1=Tue, 2=Wed, 3=Thu, 4=Fri, 5=Sat]: ");
    if (scanf("%d", &day) != 1 || day < 0 || day >= DAYS) {
        printf("[ERROR] Invalid day.\n");
        clearInputBuffer();
        return;
    }

    printf("Enter Slot [0=P1, 1=P2, 2=P3, 3=P4]: ");
    if (scanf("%d", &slot) != 1 || slot < 0 || slot >= SLOTS) {
        printf("[ERROR] Invalid slot.\n");
        clearInputBuffer();
        return;
    }

    if (timetable[day][slot].isEmpty) {
        printf("[INFO] No class scheduled in this slot.\n");
        return;
    }

    printf("\nAvailable Substitute Faculty Members:\n");
    for (int i = 0; i < TEACHER_COUNT; i++) {
        if (i == timetable[day][slot].teacherIndex) continue;
        printf("  %d: %s (%s)\n", i, teachers[i].id, teachers[i].name);
    }

    printf("Select Substitute Teacher [0-%d]: ", TEACHER_COUNT - 1);
    if (scanf("%d", &subIdx) != 1 || subIdx < 0 || subIdx >= TEACHER_COUNT || subIdx == timetable[day][slot].teacherIndex) {
        printf("[ERROR] Invalid substitute teacher selection.\n");
        clearInputBuffer();
        return;
    }

    clearInputBuffer();
    printf("Enter Instruction / Topic Note for Students: ");
    if (fgets(note, sizeof(note), stdin) != NULL) {
        note[strcspn(note, "\r\n")] = '\0';
    }

    assignSubstitute(day, slot, subIdx, note);
    printf("\n[SUCCESS] Substitute assigned! %s will cover %s on %s Period %d in %s.\n",
           teachers[subIdx].name, subjects[timetable[day][slot].subjectIndex].code,
           dayNames[day], slot + 1, rooms[timetable[day][slot].roomIndex].id);
}

void handleRestoreClassInteractive(void) {
    int day, slot;

    printf("\n--- Restore a Class to Normal Schedule ---\n");
    printf("Enter Day [0=Mon, 1=Tue, 2=Wed, 3=Thu, 4=Fri, 5=Sat]: ");
    if (scanf("%d", &day) != 1 || day < 0 || day >= DAYS) {
        printf("[ERROR] Invalid day.\n");
        clearInputBuffer();
        return;
    }

    printf("Enter Slot [0=P1, 1=P2, 2=P3, 3=P4]: ");
    if (scanf("%d", &slot) != 1 || slot < 0 || slot >= SLOTS) {
        printf("[ERROR] Invalid slot.\n");
        clearInputBuffer();
        return;
    }

    restoreClass(day, slot);
    printf("\n[SUCCESS] Class on %s Period %d restored to normal active schedule.\n", dayNames[day], slot + 1);
}

/* ─────────────────────────────────────────────────────────
   MAIN MENU LOOP
───────────────────────────────────────────────────────── */
int main(int argc, char *argv[]) {
    int choice = -1;

    initTimetable();
    placeSampleClasses();

    /* Quick command-line flag check */
    if (argc > 1 && argv[1][0] == '-') {
        printTimetable();
        printLegend();
        printAvailability();
        return 0;
    }

    while (choice != 0) {
        printf("\n=======================================================\n");
        printf("   🎓 UNIPLAN PRO - UNIVERSITY TIMETABLE ENGINE (C99)  \n");
        printf("=======================================================\n");
        printf("  [1] Display Weekly Timetable Grid & Live Notices\n");
        printf("  [2] Schedule / Add a Class (Dynamic & Clash-Checked)\n");
        printf("  [3] Teacher Action: Cancel a Class (with Reason)\n");
        printf("  [4] Teacher Action: Assign Substitute Faculty\n");
        printf("  [5] Restore Class to Normal Schedule\n");
        printf("  [6] Check Resource Availability (CRs, Labs, LTs)\n");
        printf("  [7] View Legend & Room Master (21 Venues)\n");
        printf("  [8] Auto-Generate Balanced University Schedule\n");
        printf("  [9] Export Timetable to 'timetable.txt'\n");
        printf("  [0] Exit\n");
        printf("-------------------------------------------------------\n");
        printf("Enter your choice [0-9]: ");

        int scanRes = scanf("%d", &choice);
        if (scanRes == EOF) {
            break;
        }
        if (scanRes != 1) {
            clearInputBuffer();
            choice = -1;
            continue;
        }

        switch (choice) {
            case 1:
                printTimetable();
                break;
            case 2:
                handleAddClassInteractive();
                printTimetable();
                break;
            case 3:
                handleCancelClassInteractive();
                printTimetable();
                break;
            case 4:
                handleAssignSubstituteInteractive();
                printTimetable();
                break;
            case 5:
                handleRestoreClassInteractive();
                printTimetable();
                break;
            case 6:
                printAvailability();
                break;
            case 7:
                printLegend();
                break;
            case 8:
                autoGenerateSchedule();
                printTimetable();
                break;
            case 9:
                exportTimetableToFile("timetable.txt");
                break;
            case 0:
                printf("\nExiting UniPlan Timetable Engine. Have a great day!\n");
                break;
            default:
                printf("\n[INVALID] Please choose an option between 0 and 9.\n");
                break;
        }
    }

    return 0;
}
