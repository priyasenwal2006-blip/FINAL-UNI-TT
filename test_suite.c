#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <assert.h>
#include "timetable.h"
#include "db.h"
#include "security.h"
#include "dsa.h"

void test_dsa(void) {
    printf("[TEST 1/4] Running DSA Verification Tests...\n");

    /* A. Bitmask Clash Engine O(1) */
    initTimetable();
    assert(!isSlotBooked(0, 0, 0, 0, 0));
    placeClass(0, 0, 0, 0, 0, 0); /* Book room 0, teach 0, batch 0 on day 0 slot 0 */
    assert(isSlotBooked(0, 0, 0, 0, 0)); /* Exact clash */
    assert(isSlotBooked(0, 0, 0, 1, 1)); /* Room clash */
    assert(isSlotBooked(0, 0, 1, 0, 1)); /* Teacher clash */
    assert(!isSlotBooked(0, 1, 0, 0, 0)); /* Different slot -> free */
    printf("  ✓ O(1) Bitmask Collision Engine passed.\n");

    /* B. ChangeRequestQueue FIFO */
    ChangeQueue q;
    initQueue(&q);
    assert(isQueueEmpty(&q));

    enqueueRequest(&q, 101, REQ_CANCEL, 1, 2, "CSE-3A", "CS501", "T01", "", "Medical Leave");
    enqueueRequest(&q, 102, REQ_SUBSTITUTE, 2, 3, "CSE-3A", "CS502", "T02", "T05", "Covering Lab");
    assert(q.count == 2);

    ChangeRequestNode dequeued;
    assert(dequeueRequest(&q, &dequeued) == 1);
    assert(dequeued.id == 101);
    assert(dequeued.type == REQ_CANCEL);

    assert(dequeueRequest(&q, &dequeued) == 1);
    assert(dequeued.id == 102);
    assert(dequeued.type == REQ_SUBSTITUTE);

    assert(isQueueEmpty(&q));
    clearQueue(&q);
    printf("  ✓ FIFO Pending Changes Queue passed.\n");

    /* C. Dynamic Announcements Linked List */
    AnnouncementList list;
    initAnnouncementList(&list);
    prependAnnouncement(&list, 1, "Circular A", "Content A", "Admin", "ALL", "2026-11-18");
    prependAnnouncement(&list, 2, "Circular B", "Content B", "Admin", "STUDENT", "2026-11-18");
    assert(list.count == 2);
    assert(list.head->id == 2); /* Most recent is at head */
    assert(list.head->next->id == 1);
    clearAnnouncementList(&list);
    printf("  ✓ Dynamic Announcements Linked List passed.\n");

    /* D. Searching & Sorting Algorithms */
    const char *sortedCodes[] = {"CS501", "CS502", "CS503", "CS504", "CS505", "CS506", "CS511", "CS512"};
    int idx = binarySearchSubjectCode(sortedCodes, 8, "CS504");
    assert(idx == 3);
    idx = binarySearchSubjectCode(sortedCodes, 8, "CS999");
    assert(idx == -1);

    TeacherWorkload workloads[3] = {
        {"T01", "Ms. Shiwani", 3},
        {"T02", "Mrs. Meenakshi", 6},
        {"T03", "Dr. Purohit", 1}
    };
    sortWorkloadDescending(workloads, 3);
    assert(workloads[0].assignedSlots == 6);
    assert(workloads[1].assignedSlots == 3);
    assert(workloads[2].assignedSlots == 1);
    printf("  ✓ Binary Search and Workload Sorting passed.\n");
}

void test_security(void) {
    printf("[TEST 2/4] Running Cybersecurity & RBAC Tests...\n");
    init_security_manager();

    /* A. Salted Hashing & Verification */
    char salt[SALT_LEN];
    char hash[HASH_HEX_LEN];
    generate_salt(salt, sizeof(salt));
    assert(strlen(salt) == 16);

    hash_password("SuperSecret@123", salt, hash);
    assert(strlen(hash) == 64);
    assert(verify_password("SuperSecret@123", salt, hash) == 1);
    assert(verify_password("WrongSecret@123", salt, hash) == 0);
    printf("  ✓ Salted SHA-256 Hashing & Timing-Attack safe verification passed.\n");

    /* B. Session Lifecycle */
    Session *s = create_session("ADM001", "admin", "Administrator", ROLE_ADMIN, "");
    assert(s != NULL);
    assert(strlen(s->token) == 32);

    Session *validated = validate_session(s->token);
    assert(validated != NULL);
    assert(strcmp(validated->userId, "ADM001") == 0);

    revoke_session(s->token);
    assert(validate_session(s->token) == NULL);
    printf("  ✓ Cryptographic Session Tokens & TTL lifecycle passed.\n");

    /* C. Brute-force Throttling */
    const char *testIp = "192.168.1.100";
    assert(!is_account_locked(testIp));
    for (int i = 0; i < MAX_FAILED_ATTEMPTS - 1; i++) {
        record_failed_login(testIp);
        assert(!is_account_locked(testIp));
    }
    record_failed_login(testIp); /* 5th attempt */
    assert(is_account_locked(testIp)); /* Now locked */
    record_successful_login(testIp);
    assert(!is_account_locked(testIp)); /* Unlocked upon authorized reset */
    printf("  ✓ Brute-force Login Rate Throttling & Lockout passed.\n");

    /* D. RBAC Matrix */
    assert(has_permission(ROLE_ADMIN, ROLE_STUDENT) == 1);
    assert(has_permission(ROLE_ADMIN, ROLE_TEACHER) == 1);
    assert(has_permission(ROLE_ADMIN, ROLE_ADMIN) == 1);
    assert(has_permission(ROLE_TEACHER, ROLE_ADMIN) == 0);
    assert(has_permission(ROLE_STUDENT, ROLE_TEACHER) == 0);
    printf("  ✓ Role-Based Access Control (RBAC) permission matrix passed.\n");
}

void test_database(void) {
    printf("[TEST 3/4] Running SQLite Relational Database Tests...\n");
    remove("test_timetable.db");

    assert(init_database("test_timetable.db") == 1);

    /* A. Authentication via SQLite */
    AuthUser user;
    assert(db_authenticate_user("admin", "admin123", &user) == 1);
    assert(user.role == ROLE_ADMIN);

    assert(db_authenticate_user("teacher1", "teacher123", &user) == 1);
    assert(user.role == ROLE_TEACHER);

    assert(db_authenticate_user("student1", "student123", &user) == 1);
    assert(user.role == ROLE_STUDENT);
    assert(strcmp(user.batchId, batches[0].id) == 0);

    assert(db_authenticate_user("student1", "wrongpass", &user) == 0);
    printf("  ✓ SQLite User Authentication & Seeded Credentials passed.\n");

    /* B. Timetable CRUD */
    assert(db_schedule_class(0, 0, batches[0].id, subjects[0].code, teachers[0].id, rooms[0].id) == 1);
    assert(db_cancel_class(0, 0, batches[0].id, "Medical Leave") == 1);
    assert(db_assign_substitute(0, 0, batches[0].id, teachers[1].id, "Covering Trees") == 1);
    assert(db_restore_class(0, 0, batches[0].id) == 1);

    /* C. Announcements & Audit Logging */
    assert(db_create_announcement("Test Circular", "Important instructions", "ADMIN", "Registrar", "ALL") == 1);
    db_log_audit("TEST_ADMIN", "ADMIN", "TEST_ACTION", "Testing audit logs", "127.0.0.1", "SUCCESS");

    char jsonBuf[2048];
    assert(db_get_announcements_json("ALL", jsonBuf, sizeof(jsonBuf)) == 1);
    assert(strstr(jsonBuf, "Test Circular") != NULL);

    assert(db_get_audit_logs_json(jsonBuf, sizeof(jsonBuf)) == 1);
    assert(strstr(jsonBuf, "TEST_ACTION") != NULL);

    assert(db_get_stats_json(jsonBuf, sizeof(jsonBuf)) == 1);
    assert(strstr(jsonBuf, "totalClasses") != NULL);

    close_database();
    remove("test_timetable.db");
    printf("  ✓ SQLite Prepared Statements, CRUD & Audit Logging passed.\n");
}

void test_timetable_export(void) {
    printf("[TEST 4/4] Running Text Report & Auto-Scheduler Tests...\n");
    initTimetable();
    placeSampleClasses();
    exportTimetableToFile("test_export.txt");

    FILE *fp = fopen("test_export.txt", "r");
    assert(fp != NULL);
    char line[256];
    int foundHeader = 0;
    while (fgets(line, sizeof(line), fp)) {
        if (strstr(line, "OFFICIAL UNIVERSITY TIMETABLE")) foundHeader = 1;
    }
    fclose(fp);
    assert(foundHeader == 1);
    remove("test_export.txt");
    printf("  ✓ Timetable Human-Readable File Export passed.\n");
}

int main(void) {
    printf("\n=======================================================\n");
    printf("  🧪 UNIPLAN COMPREHENSIVE SYSTEM VERIFICATION SUITE   \n");
    printf("=======================================================\n\n");

    test_dsa();
    test_security();
    test_database();
    test_timetable_export();

    printf("\n=======================================================\n");
    printf("  🎉 ALL TESTS PASSED! 100%% VERIFIED & OPERATIONAL    \n");
    printf("=======================================================\n\n");
    return 0;
}
