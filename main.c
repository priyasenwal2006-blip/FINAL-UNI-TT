#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "timetable.h"
#include "db.h"
#include "security.h"
#include "dsa.h"
#include "server.h"

void clearInputBuffer(void) {
    int c;
    while ((c = getchar()) != '\n' && c != EOF);
}

void handleAddClassInteractive(void) {
    int day, slot, subj, teach, room;

    printf("\n--- Schedule / Add a Class Dynamically ---\n");
    printf("Days: 0=Mon, 1=Tue, 2=Wed, 3=Thu, 4=Fri, 5=Sat\n");
    printf("Enter Day [0-5]: ");
    if (scanf("%d", &day) != 1 || day < 0 || day >= DAYS) {
        printf("[ERROR] Invalid day entered.\n");
        clearInputBuffer();
        return;
    }

    printf("Slots (10 Periods):\n");
    for (int s = 0; s < SLOTS; s++) {
        printf("  %d = P%d (%s)\n", s, s + 1, slotTimes[s]);
    }
    printf("Enter Slot [0-%d]: ", SLOTS - 1);
    if (scanf("%d", &slot) != 1 || slot < 0 || slot >= SLOTS) {
        printf("[ERROR] Invalid slot entered.\n");
        clearInputBuffer();
        return;
    }

    int sCount = (activeSubjectCount > 0 && activeSubjectCount <= SUBJECT_COUNT) ? activeSubjectCount : SUBJECT_COUNT;
    int tCount = (activeTeacherCount > 0 && activeTeacherCount <= TEACHER_COUNT) ? activeTeacherCount : TEACHER_COUNT;
    int rCount = (activeRoomCount > 0 && activeRoomCount <= ROOM_COUNT) ? activeRoomCount : ROOM_COUNT;

    printf("\nSubjects Master (%d Total):\n", sCount);
    for (int i = 0; i < sCount; i++) {
        if (strlen(subjects[i].code) == 0) continue;
        printf("  %3d: %-10s (%s)\n", i, subjects[i].code, subjects[i].name);
    }
    printf("Enter Subject Index [0-%d]: ", sCount - 1);
    if (scanf("%d", &subj) != 1 || subj < 0 || subj >= sCount) {
        printf("[ERROR] Invalid subject selected.\n");
        clearInputBuffer();
        return;
    }

    printf("\nFaculty Master (%d Total):\n", tCount);
    for (int i = 0; i < tCount; i++) {
        if (strlen(teachers[i].id) == 0) continue;
        printf("  %3d: %-10s (%s)\n", i, teachers[i].id, teachers[i].name);
    }
    printf("Enter Faculty Index [0-%d]: ", tCount - 1);
    if (scanf("%d", &teach) != 1 || teach < 0 || teach >= tCount) {
        printf("[ERROR] Invalid faculty selected.\n");
        clearInputBuffer();
        return;
    }

    printf("\nRooms / Venues (%d Available):\n", rCount);
    for (int i = 0; i < rCount; i++) {
        if (strlen(rooms[i].id) == 0) continue;
        printf("  %2d: %-8s [%s]\n", i, rooms[i].id, rooms[i].type);
    }
    printf("Enter Room Index [0-%d]: ", rCount - 1);
    if (scanf("%d", &room) != 1 || room < 0 || room >= rCount) {
        printf("[ERROR] Invalid room selected.\n");
        clearInputBuffer();
        return;
    }

    /* O(1) Bitmask Clash Check */
    if (!timetable[day][slot].isEmpty && !timetable[day][slot].isCancelled) {
        printf("\n[CLASH ERROR] Period %d on %s is already occupied by %s!\n",
               slot + 1, dayNames[day], subjects[timetable[day][slot].subjectIndex].code);
        return;
    }

    if (isSlotBooked(day, slot, room, teach, 0)) {
        printf("\n[CLASH DETECTED via BITMASK] Room %s or Faculty %s is already booked at %s Period %d!\n",
               rooms[room].id, teachers[teach].name, dayNames[day], slot + 1);
        return;
    }

    placeClass(day, slot, subj, teach, room, 0);
    db_sync_from_c_grid();
    db_log_audit("CLI_USER", "ADMIN", "SCHEDULE_CLASS", "Scheduled class from CLI menu", "127.0.0.1", "SUCCESS");

    printf("\n[SUCCESS] Class Scheduled! %s -> %s on %s Period %d by %s.\n",
           subjects[subj].code, rooms[room].id, dayNames[day], slot + 1, teachers[teach].name);
}

void handleCancelClassInteractive(void) {
    int day, slot;
    char reason[80];

    printf("\n--- Faculty Action: Cancel a Class ---\n");
    printf("Enter Day [0=Mon, 1=Tue, 2=Wed, 3=Thu, 4=Fri, 5=Sat]: ");
    if (scanf("%d", &day) != 1 || day < 0 || day >= DAYS) {
        printf("[ERROR] Invalid day.\n");
        clearInputBuffer();
        return;
    }

    printf("Enter Slot [0-%d for P1-P%d]: ", SLOTS - 1, SLOTS);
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
    db_sync_from_c_grid();
    db_log_audit("CLI_USER", "TEACHER", "CANCEL_CLASS", reason, "127.0.0.1", "SUCCESS");

    printf("\n[SUCCESS] Class %s on %s Period %d has been marked CANCELLED.\n",
           subjects[timetable[day][slot].subjectIndex].code, dayNames[day], slot + 1);
    printf("Notification alert broadcasted to students with reason: '%s'\n", timetable[day][slot].cancelReason);
}

void handleAssignSubstituteInteractive(void) {
    int day, slot, subIdx;
    char note[80];

    printf("\n--- Faculty Action: Assign Substitute Teacher ---\n");
    printf("Enter Day [0=Mon, 1=Tue, 2=Wed, 3=Thu, 4=Fri, 5=Sat]: ");
    if (scanf("%d", &day) != 1 || day < 0 || day >= DAYS) {
        printf("[ERROR] Invalid day.\n");
        clearInputBuffer();
        return;
    }

    printf("Enter Slot [0-%d for P1-P%d]: ", SLOTS - 1, SLOTS);
    if (scanf("%d", &slot) != 1 || slot < 0 || slot >= SLOTS) {
        printf("[ERROR] Invalid slot.\n");
        clearInputBuffer();
        return;
    }

    if (timetable[day][slot].isEmpty) {
        printf("[INFO] Slot is empty! Please schedule a class first.\n");
        return;
    }

    printf("\nAvailable Substitute Faculty Members:\n");
    for (int i = 0; i < TEACHER_COUNT; i++) {
        if (i == timetable[day][slot].teacherIndex) continue;
        printf("  %d: %s (%s)\n", i, teachers[i].id, teachers[i].name);
    }

    printf("Select Substitute Teacher [0-%d]: ", TEACHER_COUNT - 1);
    if (scanf("%d", &subIdx) != 1 || subIdx < 0 || subIdx >= TEACHER_COUNT || subIdx == timetable[day][slot].teacherIndex) {
        printf("[ERROR] Invalid substitute teacher selected.\n");
        clearInputBuffer();
        return;
    }

    clearInputBuffer();
    printf("Enter Instruction / Topic Note for Students: ");
    if (fgets(note, sizeof(note), stdin) != NULL) {
        note[strcspn(note, "\r\n")] = '\0';
    }

    assignSubstitute(day, slot, subIdx, note);
    db_sync_from_c_grid();
    db_log_audit("CLI_USER", "TEACHER", "ASSIGN_SUBSTITUTE", note, "127.0.0.1", "SUCCESS");

    printf("\n[SUCCESS] Substitute assigned! %s will cover %s on %s Period %d in %s.\n",
           teachers[subIdx].name, subjects[timetable[day][slot].subjectIndex].code,
           dayNames[day], slot + 1, rooms[timetable[day][slot].roomIndex].id);
}

void handleRestoreClassInteractive(void) {
    int day, slot;
    printf("\n--- Faculty Action: Restore Class / Remove Substitute ---\n");
    printf("Enter Day [0=Mon, 1=Tue, 2=Wed, 3=Thu, 4=Fri, 5=Sat]: ");
    if (scanf("%d", &day) != 1 || day < 0 || day >= DAYS) {
        printf("[ERROR] Invalid day.\n");
        clearInputBuffer();
        return;
    }

    printf("Enter Slot [0-%d for P1-P%d]: ", SLOTS - 1, SLOTS);
    if (scanf("%d", &slot) != 1 || slot < 0 || slot >= SLOTS) {
        printf("[ERROR] Invalid slot.\n");
        clearInputBuffer();
        return;
    }

    restoreClass(day, slot);
    db_sync_from_c_grid();
    db_log_audit("CLI_USER", "ADMIN", "RESTORE_CLASS", "Restored class", "127.0.0.1", "SUCCESS");

    printf("\n[SUCCESS] Class on %s Period %d restored to its normal schedule!\n", dayNames[day], slot + 1);
}

int main(int argc, char *argv[]) {
    int choice = -1;
    int serverPort = DEFAULT_SERVER_PORT;

    initTimetable();
    placeSampleClasses();
    init_security_manager();
    init_database("timetable.db");

    /* Command Line Mode Check */
    for (int i = 1; i < argc; i++) {
        if (strcmp(argv[i], "--server") == 0 || strcmp(argv[i], "-s") == 0 || strcmp(argv[i], "--web") == 0) {
            if (i + 1 < argc && argv[i + 1][0] != '-') {
                serverPort = atoi(argv[i + 1]);
            }
            start_web_server(serverPort, "web");
            close_database();
            return 0;
        }
        if (strcmp(argv[i], "-") == 0 || strcmp(argv[i], "-t") == 0) {
            printTimetable();
            printLegend();
            printAvailability();
            close_database();
            return 0;
        }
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
        printf("  [10] Launch Web Application Server (http://localhost:%d)\n", serverPort);
        printf("  [0] Exit\n");
        printf("-------------------------------------------------------\n");
        printf("Enter your choice [0-10]: ");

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
                db_sync_from_c_grid();
                printTimetable();
                break;
            case 9:
                exportTimetableToFile("timetable.txt");
                break;
            case 10:
                start_web_server(serverPort, "web");
                break;
            case 0:
                printf("\nExiting UniPlan Timetable Engine. Have a great day!\n");
                break;
            default:
                printf("\n[INVALID] Please choose an option between 0 and 10.\n");
                break;
        }
    }

    close_database();
    return 0;
}
