#include <stdio.h>
#include <string.h>
#include "timetable.h"

unsigned int roomBusy   [DAYS][ROOM_COUNT];
unsigned int teacherBusy[DAYS][TEACHER_COUNT];
unsigned int batchBusy  [DAYS][BATCH_COUNT];

ClassSlot timetable[DAYS][SLOTS];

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
    timetable[day][slot].isCancelled = 0;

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
    placeClass(0, 0, 0, 0, 0, 0);  /* CS501 in CR-1 */
    placeClass(0, 1, 1, 1, 1, 0);  /* CS502 in CR-2 */
    placeClass(0, 2, 2, 5, 2, 0);  /* CS503 in CR-3 */
    placeClass(0, 3, 3, 6, 3, 0);  /* CS504 in CR-4 */

    /* Tuesday */
    placeClass(1, 0, 2, 5, 2, 0);  /* CS503 in CR-3 */
    placeClass(1, 1, 4, 7, 4, 0);  /* CS505 in CR-5 */
    placeClass(1, 2, 0, 3, 0, 0);  /* CS501 in CR-1 */
    placeClass(1, 3, 7, 4, 13, 0); /* CS512 in Lab-2 */

    /* Wednesday */
    placeClass(2, 0, 1, 4, 1, 0);  /* CS502 in CR-2 */
    placeClass(2, 1, 3, 6, 3, 0);  /* CS504 in CR-4 */
    placeClass(2, 2, 4, 7, 4, 0);  /* CS505 in CR-5 */
    placeClass(2, 3, 5, 1, 18, 0); /* CS506 in LT-1 */

    /* Thursday */
    placeClass(3, 0, 2, 5, 2, 0);  /* CS503 in CR-3 */
    placeClass(3, 1, 0, 3, 0, 0);  /* CS501 in CR-1 */
    placeClass(3, 2, 1, 4, 1, 0);  /* CS502 in CR-2 */
    placeClass(3, 3, 6, 3, 12, 0); /* CS511 in Lab-1 */

    /* Friday */
    placeClass(4, 0, 4, 7, 4, 0);  /* CS505 in CR-5 */
    placeClass(4, 1, 3, 6, 3, 0);  /* CS504 in CR-4 */
    placeClass(4, 2, 5, 1, 19, 0); /* CS506 in LT-2 */
    placeClass(4, 3, 7, 4, 14, 0); /* CS512 in Lab-3 */

    /* Saturday */
    placeClass(5, 0, 0, 0, 5, 0);  /* CS501 in CR-6 */
    placeClass(5, 1, 5, 2, 20, 0); /* CS506 in LT-3 */
}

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

void printAvailability(void) {
    int d, s, r, t;

    int rCount = (activeRoomCount > 0 && activeRoomCount <= ROOM_COUNT) ? activeRoomCount : ROOM_COUNT;
    int tCount = (activeTeacherCount > 0 && activeTeacherCount <= TEACHER_COUNT) ? activeTeacherCount : TEACHER_COUNT;

    printf("\n================ ROOM AVAILABILITY (O(1) BITMASK) ================\n");
    for (r = 0; r < rCount; r++) {
        if (strlen(rooms[r].id) == 0) continue;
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
    for (t = 0; t < tCount; t++) {
        if (strlen(teachers[t].id) == 0) continue;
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

void printLegend(void) {
    int i;
    int sCount = (activeSubjectCount > 0 && activeSubjectCount <= SUBJECT_COUNT) ? activeSubjectCount : SUBJECT_COUNT;
    int tCount = (activeTeacherCount > 0 && activeTeacherCount <= TEACHER_COUNT) ? activeTeacherCount : TEACHER_COUNT;
    int rCount = (activeRoomCount > 0 && activeRoomCount <= ROOM_COUNT) ? activeRoomCount : ROOM_COUNT;

    printf("\n======================== SUBJECT MASTER (%d) ========================\n", sCount);
    for (i = 0; i < sCount; i++) {
        if (strlen(subjects[i].code) == 0) continue;
        printf("  %-10s : %s\n", subjects[i].code, subjects[i].name);
    }

    printf("\n======================== FACULTY MASTER (%d) ========================\n", tCount);
    for (i = 0; i < tCount; i++) {
        if (strlen(teachers[i].id) == 0) continue;
        printf("  %-10s : %s\n", teachers[i].id, teachers[i].name);
    }

    printf("\n================= ROOM & VENUE MASTER (%d TOTAL) =================\n", rCount);
    for (i = 0; i < rCount; i++) {
        if (strlen(rooms[i].id) == 0) continue;
        printf("  %-8s : %s\n", rooms[i].id, rooms[i].type);
    }
}

void autoGenerateSchedule(void) {
    initTimetable();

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

    fprintf(fp, "\nVENUE ALLOCATIONS:\n");
    int expRCount = (activeRoomCount > 0 && activeRoomCount <= ROOM_COUNT) ? activeRoomCount : ROOM_COUNT;
    for (i = 0; i < expRCount; i++) {
        if (strlen(rooms[i].id) == 0) continue;
        fprintf(fp, "  %-8s: %s\n", rooms[i].id, rooms[i].type);
    }

    fclose(fp);
    printf("\n[SUCCESS] Timetable successfully exported to '%s'!\n", filename);
}
