#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "db.h"
#include "timetable.h"

static sqlite3 *g_db = NULL;

static void escape_json_string(const char *src, char *dest, size_t maxLen) {
    if (!src || !dest || maxLen == 0) return;
    size_t d = 0;
    for (size_t s = 0; src[s] != '\0' && d < maxLen - 2; s++) {
        if (src[s] == '"' || src[s] == '\\') {
            if (d < maxLen - 3) {
                dest[d++] = '\\';
                dest[d++] = src[s];
            }
        } else if (src[s] == '\n') {
            if (d < maxLen - 3) { dest[d++] = '\\'; dest[d++] = 'n'; }
        } else if (src[s] == '\r') {
            /* skip */
        } else {
            dest[d++] = src[s];
        }
    }
    dest[d] = '\0';
}

int init_database(const char *dbPath) {
    int rc = sqlite3_open(dbPath ? dbPath : "timetable.db", &g_db);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB ERROR] Cannot open database: %s\n", sqlite3_errmsg(g_db));
        return 0;
    }

    /* Enable WAL mode & foreign key constraints */
    char *errMsg = NULL;
    sqlite3_exec(g_db, "PRAGMA journal_mode = WAL;", NULL, NULL, &errMsg);
    sqlite3_exec(g_db, "PRAGMA foreign_keys = ON;", NULL, NULL, &errMsg);

    const char *schemaSQL =
        "CREATE TABLE IF NOT EXISTS Admins ("
        "  id TEXT PRIMARY KEY, username TEXT UNIQUE NOT NULL, password_hash TEXT NOT NULL, "
        "  salt TEXT NOT NULL, name TEXT NOT NULL, email TEXT, created_at DATETIME DEFAULT CURRENT_TIMESTAMP"
        ");"
        "CREATE TABLE IF NOT EXISTS Teachers ("
        "  id TEXT PRIMARY KEY, username TEXT UNIQUE NOT NULL, password_hash TEXT NOT NULL, "
        "  salt TEXT NOT NULL, name TEXT NOT NULL, email TEXT, department TEXT DEFAULT 'Computer Science', "
        "  is_active INTEGER DEFAULT 1"
        ");"
        "CREATE TABLE IF NOT EXISTS Batches ("
        "  id TEXT PRIMARY KEY, name TEXT NOT NULL"
        ");"
        "CREATE TABLE IF NOT EXISTS Students ("
        "  id TEXT PRIMARY KEY, username TEXT UNIQUE NOT NULL, password_hash TEXT NOT NULL, "
        "  salt TEXT NOT NULL, name TEXT NOT NULL, batch_id TEXT NOT NULL, semester INTEGER DEFAULT 3, "
        "  FOREIGN KEY (batch_id) REFERENCES Batches(id)"
        ");"
        "CREATE TABLE IF NOT EXISTS Subjects ("
        "  code TEXT PRIMARY KEY, name TEXT NOT NULL, credits INTEGER DEFAULT 4, type TEXT DEFAULT 'Theory'"
        ");"
        "CREATE TABLE IF NOT EXISTS Classrooms ("
        "  id TEXT PRIMARY KEY, type TEXT NOT NULL, capacity INTEGER DEFAULT 60"
        ");"
        "CREATE TABLE IF NOT EXISTS Timetable ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT, day INTEGER NOT NULL, slot INTEGER NOT NULL, "
        "  batch_id TEXT NOT NULL, subject_code TEXT NOT NULL, teacher_id TEXT NOT NULL, "
        "  room_id TEXT NOT NULL, is_cancelled INTEGER DEFAULT 0, substitute_teacher_id TEXT, "
        "  cancel_reason TEXT, substitute_note TEXT, updated_at DATETIME DEFAULT CURRENT_TIMESTAMP, "
        "  FOREIGN KEY (batch_id) REFERENCES Batches(id), "
        "  FOREIGN KEY (subject_code) REFERENCES Subjects(code), "
        "  FOREIGN KEY (teacher_id) REFERENCES Teachers(id), "
        "  FOREIGN KEY (substitute_teacher_id) REFERENCES Teachers(id), "
        "  FOREIGN KEY (room_id) REFERENCES Classrooms(id), "
        "  UNIQUE (day, slot, batch_id)"
        ");"
        "CREATE TABLE IF NOT EXISTS Announcements ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT, title TEXT NOT NULL, content TEXT NOT NULL, "
        "  author_role TEXT NOT NULL, author_name TEXT NOT NULL, target_role TEXT DEFAULT 'ALL', "
        "  created_at DATETIME DEFAULT CURRENT_TIMESTAMP"
        ");"
        "CREATE TABLE IF NOT EXISTS Audit_Logs ("
        "  id INTEGER PRIMARY KEY AUTOINCREMENT, timestamp DATETIME DEFAULT CURRENT_TIMESTAMP, "
        "  user_id TEXT NOT NULL, role TEXT NOT NULL, action TEXT NOT NULL, "
        "  details TEXT, ip_address TEXT, status TEXT DEFAULT 'SUCCESS'"
        ");";

    rc = sqlite3_exec(g_db, schemaSQL, NULL, NULL, &errMsg);
    if (rc != SQLITE_OK) {
        fprintf(stderr, "[DB ERROR] Failed to create schema: %s\n", errMsg);
        sqlite3_free(errMsg);
        return 0;
    }

    seed_database_if_empty();
    db_sync_to_c_grid();
    return 1;
}

void close_database(void) {
    if (g_db) {
        sqlite3_close(g_db);
        g_db = NULL;
    }
}

int seed_database_if_empty(void) {
    if (!g_db) return 0;

    sqlite3_stmt *stmt;
    int adminCount = 0;
    if (sqlite3_prepare_v2(g_db, "SELECT COUNT(*) FROM Admins;", -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            adminCount = sqlite3_column_int(stmt, 0);
        }
        sqlite3_finalize(stmt);
    }

    if (adminCount > 0) {
        return 1; /* Already seeded */
    }

    /* 1. Seed Default Admin */
    db_create_user("ADM001", "admin", "admin123", "Chief Administrator", ROLE_ADMIN, "Administration");

    /* 2. Seed Batches */
    const char *batchSQL = "INSERT OR IGNORE INTO Batches (id, name) VALUES (?, ?);";
    if (sqlite3_prepare_v2(g_db, batchSQL, -1, &stmt, NULL) == SQLITE_OK) {
        for (int i = 0; i < BATCH_COUNT; i++) {
            sqlite3_bind_text(stmt, 1, batches[i].id, -1, SQLITE_STATIC);
            sqlite3_bind_text(stmt, 2, batches[i].name, -1, SQLITE_STATIC);
            sqlite3_step(stmt);
            sqlite3_reset(stmt);
        }
        sqlite3_finalize(stmt);
    }

    /* 3. Seed Subjects */
    const char *subjSQL = "INSERT OR IGNORE INTO Subjects (code, name, type) VALUES (?, ?, ?);";
    if (sqlite3_prepare_v2(g_db, subjSQL, -1, &stmt, NULL) == SQLITE_OK) {
        for (int i = 0; i < SUBJECT_COUNT; i++) {
            sqlite3_bind_text(stmt, 1, subjects[i].code, -1, SQLITE_STATIC);
            sqlite3_bind_text(stmt, 2, subjects[i].name, -1, SQLITE_STATIC);
            sqlite3_bind_text(stmt, 3, (i >= 6 ? "Lab" : "Theory"), -1, SQLITE_STATIC);
            sqlite3_step(stmt);
            sqlite3_reset(stmt);
        }
        sqlite3_finalize(stmt);
    }

    /* 4. Seed Classrooms (21 Venues) */
    const char *roomSQL = "INSERT OR IGNORE INTO Classrooms (id, type) VALUES (?, ?);";
    if (sqlite3_prepare_v2(g_db, roomSQL, -1, &stmt, NULL) == SQLITE_OK) {
        for (int i = 0; i < ROOM_COUNT; i++) {
            sqlite3_bind_text(stmt, 1, rooms[i].id, -1, SQLITE_STATIC);
            sqlite3_bind_text(stmt, 2, rooms[i].type, -1, SQLITE_STATIC);
            sqlite3_step(stmt);
            sqlite3_reset(stmt);
        }
        sqlite3_finalize(stmt);
    }

    /* 5. Seed Teachers */
    for (int i = 0; i < TEACHER_COUNT; i++) {
        char username[32];
        snprintf(username, sizeof(username), "teacher%d", i + 1);
        db_create_user(teachers[i].id, username, "teacher123", teachers[i].name, ROLE_TEACHER, "CSE");
    }

    /* 6. Seed Students */
    const char *defaultBatch = (activeBatchCount > 0 && strlen(batches[0].id) > 0) ? batches[0].id : "BCA-1-A1";
    db_create_user("STU101", "student1", "student123", "Aarav Sharma", ROLE_STUDENT, defaultBatch);
    db_create_user("STU102", "student2", "student123", "Diya Patel",   ROLE_STUDENT, defaultBatch);
    db_create_user("STU201", "student3", "student123", "Rohan Verma",  ROLE_STUDENT, defaultBatch);
    db_create_user("CYBER01", "student4", "student123", "Priya Singh",  ROLE_STUDENT, defaultBatch);

    /* 7. Seed Initial Announcements */
    db_create_announcement("Mid-Term Schedule Finalized",
                           "The timetable for Semester 3 has been officially released. Check room assignments.",
                           "ADMIN", "Academic Registrar", "ALL");
    db_create_announcement("DBMS Lab Guidelines",
                           "All students are advised to bring their SQL notebooks for Lab-4 sessions.",
                           "TEACHER", "Dr. Rajiv Sharma", "STUDENT");

    /* 8. Seed Timetable matching teammate's placeSampleClasses */
    db_sync_from_c_grid();
    return 1;
}

int db_create_user(const char *id, const char *username, const char *rawPassword,
                    const char *name, UserRole role, const char *batchOrDept) {
    if (!g_db || !username || !rawPassword || !name) return 0;

    char salt[SALT_LEN];
    char hash[HASH_HEX_LEN];
    generate_salt(salt, sizeof(salt));
    hash_password(rawPassword, salt, hash);

    const char *sql = NULL;
    if (role == ROLE_ADMIN) {
        sql = "INSERT INTO Admins (id, username, password_hash, salt, name, email) VALUES (?, ?, ?, ?, ?, ?);";
    } else if (role == ROLE_TEACHER) {
        sql = "INSERT INTO Teachers (id, username, password_hash, salt, name, department) VALUES (?, ?, ?, ?, ?, ?);";
    } else if (role == ROLE_STUDENT) {
        sql = "INSERT INTO Students (id, username, password_hash, salt, name, batch_id) VALUES (?, ?, ?, ?, ?, ?);";
    } else {
        return 0;
    }

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    char emailBuf[64];
    snprintf(emailBuf, sizeof(emailBuf), "%s@university.edu", username);

    sqlite3_bind_text(stmt, 1, id, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, username, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, hash, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 4, salt, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 5, name, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 6, (role == ROLE_ADMIN ? emailBuf : (batchOrDept ? batchOrDept : "")), -1, SQLITE_STATIC);

    int res = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return res;
}

int db_authenticate_user(const char *username, const char *password, AuthUser *outUser) {
    if (!g_db || !username || !password || !outUser) return 0;

    /* Check Admins */
    const char *adminSQL = "SELECT id, username, password_hash, salt, name FROM Admins WHERE username = ?;";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, adminSQL, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            const char *id = (const char *)sqlite3_column_text(stmt, 0);
            const char *uname = (const char *)sqlite3_column_text(stmt, 1);
            const char *hash = (const char *)sqlite3_column_text(stmt, 2);
            const char *salt = (const char *)sqlite3_column_text(stmt, 3);
            const char *name = (const char *)sqlite3_column_text(stmt, 4);

            if (verify_password(password, salt, hash)) {
                strncpy(outUser->id, id, sizeof(outUser->id) - 1);
                strncpy(outUser->username, uname, sizeof(outUser->username) - 1);
                strncpy(outUser->name, name, sizeof(outUser->name) - 1);
                outUser->role = ROLE_ADMIN;
                outUser->batchId[0] = '\0';
                sqlite3_finalize(stmt);
                return 1;
            }
        }
        sqlite3_finalize(stmt);
    }

    /* Check Teachers */
    const char *teachSQL = "SELECT id, username, password_hash, salt, name FROM Teachers WHERE username = ? OR id = ?;";
    if (sqlite3_prepare_v2(g_db, teachSQL, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 2, username, -1, SQLITE_STATIC);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            const char *id = (const char *)sqlite3_column_text(stmt, 0);
            const char *uname = (const char *)sqlite3_column_text(stmt, 1);
            const char *hash = (const char *)sqlite3_column_text(stmt, 2);
            const char *salt = (const char *)sqlite3_column_text(stmt, 3);
            const char *name = (const char *)sqlite3_column_text(stmt, 4);

            if (verify_password(password, salt, hash)) {
                strncpy(outUser->id, id, sizeof(outUser->id) - 1);
                strncpy(outUser->username, uname, sizeof(outUser->username) - 1);
                strncpy(outUser->name, name, sizeof(outUser->name) - 1);
                outUser->role = ROLE_TEACHER;
                outUser->batchId[0] = '\0';
                sqlite3_finalize(stmt);
                return 1;
            }
        }
        sqlite3_finalize(stmt);
    }

    /* Check Students */
    const char *stuSQL = "SELECT id, username, password_hash, salt, name, batch_id FROM Students WHERE username = ? OR id = ?;";
    if (sqlite3_prepare_v2(g_db, stuSQL, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, username, -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 2, username, -1, SQLITE_STATIC);
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            const char *id = (const char *)sqlite3_column_text(stmt, 0);
            const char *uname = (const char *)sqlite3_column_text(stmt, 1);
            const char *hash = (const char *)sqlite3_column_text(stmt, 2);
            const char *salt = (const char *)sqlite3_column_text(stmt, 3);
            const char *name = (const char *)sqlite3_column_text(stmt, 4);
            const char *batch = (const char *)sqlite3_column_text(stmt, 5);

            if (verify_password(password, salt, hash)) {
                strncpy(outUser->id, id, sizeof(outUser->id) - 1);
                strncpy(outUser->username, uname, sizeof(outUser->username) - 1);
                strncpy(outUser->name, name, sizeof(outUser->name) - 1);
                outUser->role = ROLE_STUDENT;
                strncpy(outUser->batchId, batch ? batch : "CSE-3A", sizeof(outUser->batchId) - 1);
                sqlite3_finalize(stmt);
                return 1;
            }
        }
        sqlite3_finalize(stmt);
    }

    return 0;
}

int db_sync_from_c_grid(void) {
    if (!g_db) return 0;

    sqlite3_exec(g_db, "DELETE FROM Timetable;", NULL, NULL, NULL);

    const char *sql =
        "INSERT INTO Timetable (day, slot, batch_id, subject_code, teacher_id, room_id, is_cancelled, "
        "                       substitute_teacher_id, cancel_reason, substitute_note) "
        "VALUES (?, ?, ?, ?, ?, ?, ?, ?, ?, ?);";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    sqlite3_exec(g_db, "BEGIN TRANSACTION;", NULL, NULL, NULL);

    for (int d = 0; d < DAYS; d++) {
        for (int s = 0; s < SLOTS; s++) {
            ClassSlot *cs = &timetable[d][s];
            if (!cs->isEmpty) {
                sqlite3_bind_int(stmt, 1, d);
                sqlite3_bind_int(stmt, 2, s);
                sqlite3_bind_text(stmt, 3, batches[cs->batchIndex].id, -1, SQLITE_STATIC);
                sqlite3_bind_text(stmt, 4, subjects[cs->subjectIndex].code, -1, SQLITE_STATIC);
                sqlite3_bind_text(stmt, 5, teachers[cs->teacherIndex].id, -1, SQLITE_STATIC);
                sqlite3_bind_text(stmt, 6, rooms[cs->roomIndex].id, -1, SQLITE_STATIC);
                sqlite3_bind_int(stmt, 7, cs->isCancelled);

                if (cs->substituteTeacherIndex >= 0 && cs->substituteTeacherIndex < TEACHER_COUNT) {
                    sqlite3_bind_text(stmt, 8, teachers[cs->substituteTeacherIndex].id, -1, SQLITE_STATIC);
                } else {
                    sqlite3_bind_null(stmt, 8);
                }

                sqlite3_bind_text(stmt, 9, cs->cancelReason, -1, SQLITE_STATIC);
                sqlite3_bind_text(stmt, 10, cs->substituteNote, -1, SQLITE_STATIC);

                sqlite3_step(stmt);
                sqlite3_reset(stmt);
            }
        }
    }

    sqlite3_exec(g_db, "COMMIT;", NULL, NULL, NULL);
    sqlite3_finalize(stmt);
    return 1;
}

int db_sync_to_c_grid(void) {
    if (!g_db) return 0;

    initTimetable();

    const char *sql = "SELECT day, slot, batch_id, subject_code, teacher_id, room_id, is_cancelled, "
                      "       substitute_teacher_id, cancel_reason, substitute_note FROM Timetable;";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        int d = sqlite3_column_int(stmt, 0);
        int s = sqlite3_column_int(stmt, 1);
        const char *bId = (const char *)sqlite3_column_text(stmt, 2);
        const char *sCode = (const char *)sqlite3_column_text(stmt, 3);
        const char *tId = (const char *)sqlite3_column_text(stmt, 4);
        const char *rId = (const char *)sqlite3_column_text(stmt, 5);
        int isCanc = sqlite3_column_int(stmt, 6);
        const char *subTId = (const char *)sqlite3_column_text(stmt, 7);
        const char *reason = (const char *)sqlite3_column_text(stmt, 8);
        const char *note = (const char *)sqlite3_column_text(stmt, 9);

        int subjIdx = 0, teachIdx = 0, roomIdx = 0, batchIdx = 0;
        for (int i = 0; i < SUBJECT_COUNT; i++) {
            if (strcmp(subjects[i].code, sCode) == 0) { subjIdx = i; break; }
        }
        for (int i = 0; i < TEACHER_COUNT; i++) {
            if (strcmp(teachers[i].id, tId) == 0) { teachIdx = i; break; }
        }
        for (int i = 0; i < ROOM_COUNT; i++) {
            if (strcmp(rooms[i].id, rId) == 0) { roomIdx = i; break; }
        }
        for (int i = 0; i < BATCH_COUNT; i++) {
            if (bId && strcmp(batches[i].id, bId) == 0) { batchIdx = i; break; }
        }

        placeClass(d, s, subjIdx, teachIdx, roomIdx, batchIdx);
        if (isCanc) {
            cancelClass(d, s, reason);
        }
        if (subTId && strlen(subTId) > 0) {
            int subIdx = -1;
            for (int i = 0; i < TEACHER_COUNT; i++) {
                if (strcmp(teachers[i].id, subTId) == 0) { subIdx = i; break; }
            }
            if (subIdx >= 0) {
                assignSubstitute(d, s, subIdx, note);
            }
        }
    }

    sqlite3_finalize(stmt);
    return 1;
}

int db_schedule_class(int day, int slot, const char *batchId, const char *subjCode,
                       const char *teacherId, const char *roomId) {
    if (!g_db) return 0;

    const char *sql =
        "INSERT INTO Timetable (day, slot, batch_id, subject_code, teacher_id, room_id, is_cancelled) "
        "VALUES (?, ?, ?, ?, ?, ?, 0) "
        "ON CONFLICT(day, slot, batch_id) DO UPDATE SET "
        "subject_code=excluded.subject_code, teacher_id=excluded.teacher_id, room_id=excluded.room_id, "
        "is_cancelled=0, substitute_teacher_id=NULL, cancel_reason=NULL, substitute_note=NULL;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    sqlite3_bind_int(stmt, 1, day);
    sqlite3_bind_int(stmt, 2, slot);
    sqlite3_bind_text(stmt, 3, batchId ? batchId : "CSE-3A", -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 4, subjCode, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 5, teacherId, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 6, roomId, -1, SQLITE_STATIC);

    int res = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);

    if (res) db_sync_to_c_grid();
    return res;
}

int db_cancel_class(int day, int slot, const char *batchId, const char *reason) {
    if (!g_db) return 0;

    const char *sql = "UPDATE Timetable SET is_cancelled = 1, cancel_reason = ? "
                      "WHERE day = ? AND slot = ? AND batch_id = ?;";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    sqlite3_bind_text(stmt, 1, reason ? reason : "Faculty Medical Leave", -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 2, day);
    sqlite3_bind_int(stmt, 3, slot);
    sqlite3_bind_text(stmt, 4, batchId ? batchId : "CSE-3A", -1, SQLITE_STATIC);

    int res = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);

    if (res) db_sync_to_c_grid();
    return res;
}

int db_assign_substitute(int day, int slot, const char *batchId,
                          const char *subTeacherId, const char *note) {
    if (!g_db) return 0;

    const char *sql = "UPDATE Timetable SET is_cancelled = 0, substitute_teacher_id = ?, substitute_note = ? "
                      "WHERE day = ? AND slot = ? AND batch_id = ?;";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    sqlite3_bind_text(stmt, 1, subTeacherId, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, note ? note : "Covering scheduled lecture", -1, SQLITE_STATIC);
    sqlite3_bind_int(stmt, 3, day);
    sqlite3_bind_int(stmt, 4, slot);
    sqlite3_bind_text(stmt, 5, batchId ? batchId : "CSE-3A", -1, SQLITE_STATIC);

    int res = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);

    if (res) db_sync_to_c_grid();
    return res;
}

int db_restore_class(int day, int slot, const char *batchId) {
    if (!g_db) return 0;

    const char *sql = "UPDATE Timetable SET is_cancelled = 0, cancel_reason = NULL, "
                      "substitute_teacher_id = NULL, substitute_note = NULL "
                      "WHERE day = ? AND slot = ? AND batch_id = ?;";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    sqlite3_bind_int(stmt, 1, day);
    sqlite3_bind_int(stmt, 2, slot);
    sqlite3_bind_text(stmt, 3, batchId ? batchId : "CSE-3A", -1, SQLITE_STATIC);

    int res = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);

    if (res) db_sync_to_c_grid();
    return res;
}

int db_delete_class(int day, int slot, const char *batchId) {
    if (!g_db) return 0;

    const char *sql = "DELETE FROM Timetable WHERE day = ? AND slot = ? AND batch_id = ?;";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    sqlite3_bind_int(stmt, 1, day);
    sqlite3_bind_int(stmt, 2, slot);
    sqlite3_bind_text(stmt, 3, batchId ? batchId : "CSE-3A", -1, SQLITE_STATIC);

    int res = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);

    if (res) db_sync_to_c_grid();
    return res;
}

int db_auto_generate_schedule(void) {
    autoGenerateSchedule();
    return db_sync_from_c_grid();
}

int db_get_timetable_json(const char *batchFilter, const char *teacherFilter,
                           char *outJson, size_t maxLen) {
    if (!g_db || !outJson || maxLen < 16) return 0;

    const char *sql =
        "SELECT t.day, t.slot, t.batch_id, t.subject_code, s.name as subject_name, "
        "       t.teacher_id, te.name as teacher_name, t.room_id, r.type as room_type, "
        "       t.is_cancelled, t.substitute_teacher_id, st.name as sub_teacher_name, "
        "       t.cancel_reason, t.substitute_note "
        "FROM Timetable t "
        "JOIN Subjects s ON t.subject_code = s.code "
        "JOIN Teachers te ON t.teacher_id = te.id "
        "JOIN Classrooms r ON t.room_id = r.id "
        "LEFT JOIN Teachers st ON t.substitute_teacher_id = st.id "
        "WHERE (?1 IS NULL OR t.batch_id = ?1) "
        "  AND (?2 IS NULL OR t.teacher_id = ?2 OR t.substitute_teacher_id = ?2) "
        "ORDER BY t.day, t.slot;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    if (batchFilter && strlen(batchFilter) > 0) {
        sqlite3_bind_text(stmt, 1, batchFilter, -1, SQLITE_STATIC);
    } else {
        sqlite3_bind_null(stmt, 1);
    }

    if (teacherFilter && strlen(teacherFilter) > 0) {
        sqlite3_bind_text(stmt, 2, teacherFilter, -1, SQLITE_STATIC);
    } else {
        sqlite3_bind_null(stmt, 2);
    }

    size_t offset = snprintf(outJson, maxLen, "[");
    int first = 1;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first && offset < maxLen - 2) {
            outJson[offset++] = ',';
        }
        first = 0;

        int d = sqlite3_column_int(stmt, 0);
        int s = sqlite3_column_int(stmt, 1);
        const char *bId = (const char *)sqlite3_column_text(stmt, 2);
        const char *sCode = (const char *)sqlite3_column_text(stmt, 3);
        const char *sName = (const char *)sqlite3_column_text(stmt, 4);
        const char *tId = (const char *)sqlite3_column_text(stmt, 5);
        const char *tName = (const char *)sqlite3_column_text(stmt, 6);
        const char *rId = (const char *)sqlite3_column_text(stmt, 7);
        const char *rType = (const char *)sqlite3_column_text(stmt, 8);
        int isCanc = sqlite3_column_int(stmt, 9);
        const char *subId = (const char *)sqlite3_column_text(stmt, 10);
        const char *subName = (const char *)sqlite3_column_text(stmt, 11);
        const char *reason = (const char *)sqlite3_column_text(stmt, 12);
        const char *note = (const char *)sqlite3_column_text(stmt, 13);

        char escSName[100], escTName[100], escSubName[100], escReason[100], escNote[100];
        escape_json_string(sName ? sName : "", escSName, sizeof(escSName));
        escape_json_string(tName ? tName : "", escTName, sizeof(escTName));
        escape_json_string(subName ? subName : "", escSubName, sizeof(escSubName));
        escape_json_string(reason ? reason : "", escReason, sizeof(escReason));
        escape_json_string(note ? note : "", escNote, sizeof(escNote));

        int written = snprintf(outJson + offset, maxLen - offset,
            "{\"day\":%d,\"slot\":%d,\"dayName\":\"%s\",\"slotTime\":\"%s\","
            "\"batchId\":\"%s\",\"subjectCode\":\"%s\",\"subjectName\":\"%s\","
            "\"teacherId\":\"%s\",\"teacherName\":\"%s\",\"roomId\":\"%s\",\"roomType\":\"%s\","
            "\"isCancelled\":%d,\"substituteTeacherId\":\"%s\",\"substituteTeacherName\":\"%s\","
            "\"cancelReason\":\"%s\",\"substituteNote\":\"%s\"}",
            d, s, dayNames[d], slotTimes[s],
            bId ? bId : "", sCode ? sCode : "", escSName,
            tId ? tId : "", escTName, rId ? rId : "", rType ? rType : "",
            isCanc, subId ? subId : "", escSubName, escReason, escNote);

        if (written > 0) offset += written;
        if (offset >= maxLen - 10) break;
    }

    sqlite3_finalize(stmt);
    if (offset < maxLen - 2) {
        outJson[offset++] = ']';
        outJson[offset] = '\0';
    }
    return 1;
}

int db_get_masters_json(char *outJson, size_t maxLen) {
    if (!g_db || !outJson || maxLen < 64) return 0;

    size_t offset = snprintf(outJson, maxLen, "{\"subjects\":[");
    sqlite3_stmt *stmt;

    /* Subjects from database */
    if (sqlite3_prepare_v2(g_db, "SELECT code, name FROM Subjects ORDER BY code;", -1, &stmt, NULL) == SQLITE_OK) {
        int first = 1;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const char *code = (const char *)sqlite3_column_text(stmt, 0);
            const char *name = (const char *)sqlite3_column_text(stmt, 1);
            char escName[128];
            escape_json_string(name ? name : "", escName, sizeof(escName));
            offset += snprintf(outJson + offset, maxLen - offset, "%s{\"code\":\"%s\",\"name\":\"%s\"}",
                               (!first ? "," : ""), code ? code : "", escName);
            first = 0;
            if (offset >= maxLen - 200) break;
        }
        sqlite3_finalize(stmt);
    }

    /* Teachers from database */
    offset += snprintf(outJson + offset, maxLen - offset, "],\"teachers\":[");
    if (sqlite3_prepare_v2(g_db, "SELECT id, name FROM Teachers ORDER BY name;", -1, &stmt, NULL) == SQLITE_OK) {
        int first = 1;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const char *id = (const char *)sqlite3_column_text(stmt, 0);
            const char *name = (const char *)sqlite3_column_text(stmt, 1);
            char escName[128];
            escape_json_string(name ? name : "", escName, sizeof(escName));
            offset += snprintf(outJson + offset, maxLen - offset, "%s{\"id\":\"%s\",\"name\":\"%s\"}",
                               (!first ? "," : ""), id ? id : "", escName);
            first = 0;
            if (offset >= maxLen - 200) break;
        }
        sqlite3_finalize(stmt);
    }

    /* Classrooms from database */
    offset += snprintf(outJson + offset, maxLen - offset, "],\"rooms\":[");
    if (sqlite3_prepare_v2(g_db, "SELECT id, type FROM Classrooms ORDER BY id;", -1, &stmt, NULL) == SQLITE_OK) {
        int first = 1;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const char *id = (const char *)sqlite3_column_text(stmt, 0);
            const char *type = (const char *)sqlite3_column_text(stmt, 1);
            char escType[128];
            escape_json_string(type ? type : "", escType, sizeof(escType));
            offset += snprintf(outJson + offset, maxLen - offset, "%s{\"id\":\"%s\",\"type\":\"%s\"}",
                               (!first ? "," : ""), id ? id : "", escType);
            first = 0;
            if (offset >= maxLen - 200) break;
        }
        sqlite3_finalize(stmt);
    }

    /* Batches from database */
    offset += snprintf(outJson + offset, maxLen - offset, "],\"batches\":[");
    if (sqlite3_prepare_v2(g_db, "SELECT id, name FROM Batches ORDER BY id;", -1, &stmt, NULL) == SQLITE_OK) {
        int first = 1;
        while (sqlite3_step(stmt) == SQLITE_ROW) {
            const char *id = (const char *)sqlite3_column_text(stmt, 0);
            const char *name = (const char *)sqlite3_column_text(stmt, 1);
            char escName[128];
            escape_json_string(name ? name : "", escName, sizeof(escName));
            offset += snprintf(outJson + offset, maxLen - offset, "%s{\"id\":\"%s\",\"name\":\"%s\"}",
                               (!first ? "," : ""), id ? id : "", escName);
            first = 0;
            if (offset >= maxLen - 200) break;
        }
        sqlite3_finalize(stmt);
    }

    offset += snprintf(outJson + offset, maxLen - offset, "]}");
    return 1;
}

int db_get_stats_json(char *outJson, size_t maxLen) {
    if (!g_db || !outJson || maxLen < 64) return 0;

    int totalClasses = 0, cancelledClasses = 0, substituteClasses = 0;
    sqlite3_stmt *stmt;

    if (sqlite3_prepare_v2(g_db,
        "SELECT COUNT(*), "
        "       COALESCE(SUM(CASE WHEN is_cancelled = 1 THEN 1 ELSE 0 END), 0), "
        "       COALESCE(SUM(CASE WHEN substitute_teacher_id IS NOT NULL THEN 1 ELSE 0 END), 0) "
        "FROM Timetable;", -1, &stmt, NULL) == SQLITE_OK) {
        if (sqlite3_step(stmt) == SQLITE_ROW) {
            totalClasses = sqlite3_column_int(stmt, 0);
            cancelledClasses = sqlite3_column_int(stmt, 1);
            substituteClasses = sqlite3_column_int(stmt, 2);
        }
        sqlite3_finalize(stmt);
    }

    int activeClasses = totalClasses - cancelledClasses;
    snprintf(outJson, maxLen,
        "{\"totalClasses\":%d,\"activeClasses\":%d,\"cancelledClasses\":%d,"
        "\"substituteClasses\":%d,\"totalRooms\":%d,\"totalTeachers\":%d,\"totalBatches\":%d}",
        totalClasses, activeClasses, cancelledClasses, substituteClasses,
        ROOM_COUNT, TEACHER_COUNT, BATCH_COUNT);
    return 1;
}

int db_get_announcements_json(const char *roleFilter, char *outJson, size_t maxLen) {
    if (!g_db || !outJson || maxLen < 16) return 0;

    const char *sql =
        "SELECT id, title, content, author_role, author_name, target_role, created_at "
        "FROM Announcements "
        "WHERE target_role = 'ALL' OR (?1 IS NOT NULL AND target_role = ?1) "
        "ORDER BY id DESC LIMIT 20;";

    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    if (roleFilter && strlen(roleFilter) > 0) {
        sqlite3_bind_text(stmt, 1, roleFilter, -1, SQLITE_STATIC);
    } else {
        sqlite3_bind_null(stmt, 1);
    }

    size_t offset = snprintf(outJson, maxLen, "[");
    int first = 1;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first && offset < maxLen - 2) {
            outJson[offset++] = ',';
        }
        first = 0;

        int id = sqlite3_column_int(stmt, 0);
        const char *title = (const char *)sqlite3_column_text(stmt, 1);
        const char *content = (const char *)sqlite3_column_text(stmt, 2);
        const char *aRole = (const char *)sqlite3_column_text(stmt, 3);
        const char *aName = (const char *)sqlite3_column_text(stmt, 4);
        const char *tRole = (const char *)sqlite3_column_text(stmt, 5);
        const char *date = (const char *)sqlite3_column_text(stmt, 6);

        char escTitle[120], escContent[300], escAuthor[100];
        escape_json_string(title ? title : "", escTitle, sizeof(escTitle));
        escape_json_string(content ? content : "", escContent, sizeof(escContent));
        escape_json_string(aName ? aName : "", escAuthor, sizeof(escAuthor));

        int w = snprintf(outJson + offset, maxLen - offset,
            "{\"id\":%d,\"title\":\"%s\",\"content\":\"%s\",\"authorRole\":\"%s\","
            "\"authorName\":\"%s\",\"targetRole\":\"%s\",\"createdAt\":\"%s\"}",
            id, escTitle, escContent, aRole ? aRole : "", escAuthor, tRole ? tRole : "ALL", date ? date : "");
        if (w > 0) offset += w;
    }

    sqlite3_finalize(stmt);
    if (offset < maxLen - 2) {
        outJson[offset++] = ']';
        outJson[offset] = '\0';
    }
    return 1;
}

int db_create_announcement(const char *title, const char *content,
                            const char *authorRole, const char *authorName,
                            const char *targetRole) {
    if (!g_db || !title || !content) return 0;

    const char *sql = "INSERT INTO Announcements (title, content, author_role, author_name, target_role) "
                      "VALUES (?, ?, ?, ?, ?);";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    sqlite3_bind_text(stmt, 1, title, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 2, content, -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 3, authorRole ? authorRole : "ADMIN", -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 4, authorName ? authorName : "System", -1, SQLITE_STATIC);
    sqlite3_bind_text(stmt, 5, targetRole ? targetRole : "ALL", -1, SQLITE_STATIC);

    int res = (sqlite3_step(stmt) == SQLITE_DONE);
    sqlite3_finalize(stmt);
    return res;
}

int db_get_audit_logs_json(char *outJson, size_t maxLen) {
    if (!g_db || !outJson || maxLen < 16) return 0;

    const char *sql = "SELECT id, timestamp, user_id, role, action, details, ip_address, status "
                      "FROM Audit_Logs ORDER BY id DESC LIMIT 50;";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) != SQLITE_OK) return 0;

    size_t offset = snprintf(outJson, maxLen, "[");
    int first = 1;

    while (sqlite3_step(stmt) == SQLITE_ROW) {
        if (!first && offset < maxLen - 2) {
            outJson[offset++] = ',';
        }
        first = 0;

        int id = sqlite3_column_int(stmt, 0);
        const char *timeStr = (const char *)sqlite3_column_text(stmt, 1);
        const char *userId = (const char *)sqlite3_column_text(stmt, 2);
        const char *role = (const char *)sqlite3_column_text(stmt, 3);
        const char *action = (const char *)sqlite3_column_text(stmt, 4);
        const char *details = (const char *)sqlite3_column_text(stmt, 5);
        const char *ip = (const char *)sqlite3_column_text(stmt, 6);
        const char *status = (const char *)sqlite3_column_text(stmt, 7);

        char escDetails[200];
        escape_json_string(details ? details : "", escDetails, sizeof(escDetails));

        int w = snprintf(outJson + offset, maxLen - offset,
            "{\"id\":%d,\"timestamp\":\"%s\",\"userId\":\"%s\",\"role\":\"%s\","
            "\"action\":\"%s\",\"details\":\"%s\",\"ip\":\"%s\",\"status\":\"%s\"}",
            id, timeStr ? timeStr : "", userId ? userId : "", role ? role : "",
            action ? action : "", escDetails, ip ? ip : "", status ? status : "SUCCESS");
        if (w > 0) offset += w;
    }

    sqlite3_finalize(stmt);
    if (offset < maxLen - 2) {
        outJson[offset++] = ']';
        outJson[offset] = '\0';
    }
    return 1;
}

void db_log_audit(const char *userId, const char *role, const char *action,
                  const char *details, const char *ipAddress, const char *status) {
    if (!g_db) return;

    const char *sql = "INSERT INTO Audit_Logs (user_id, role, action, details, ip_address, status) "
                      "VALUES (?, ?, ?, ?, ?, ?);";
    sqlite3_stmt *stmt;
    if (sqlite3_prepare_v2(g_db, sql, -1, &stmt, NULL) == SQLITE_OK) {
        sqlite3_bind_text(stmt, 1, userId ? userId : "ANONYMOUS", -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 2, role ? role : "SYSTEM", -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 3, action ? action : "UNKNOWN", -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 4, details ? details : "", -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 5, ipAddress ? ipAddress : "127.0.0.1", -1, SQLITE_STATIC);
        sqlite3_bind_text(stmt, 6, status ? status : "SUCCESS", -1, SQLITE_STATIC);
        sqlite3_step(stmt);
        sqlite3_finalize(stmt);
    }
}

int db_get_availability_json(char *outJson, size_t maxLen) {
    if (!outJson || maxLen < 256) return 0;

    int rCount = (activeRoomCount > 0 && activeRoomCount <= ROOM_COUNT) ? activeRoomCount : ROOM_COUNT;
    int tCount = (activeTeacherCount > 0 && activeTeacherCount <= TEACHER_COUNT) ? activeTeacherCount : TEACHER_COUNT;

    size_t offset = snprintf(outJson, maxLen, "{\"rooms\":[");
    int firstR = 1;
    for (int r = 0; r < rCount; r++) {
        if (strlen(rooms[r].id) == 0) continue;
        offset += snprintf(outJson + offset, maxLen - offset,
            "%s{\"id\":\"%s\",\"type\":\"%s\",\"days\":[",
            (!firstR ? "," : ""), rooms[r].id, rooms[r].type);
        firstR = 0;

        for (int d = 0; d < DAYS; d++) {
            offset += snprintf(outJson + offset, maxLen - offset, "%s[", (d > 0 ? "," : ""));
            for (int s = 0; s < SLOTS; s++) {
                int booked = (roomBusy[d][r] & (1u << s)) ? 1 : 0;
                offset += snprintf(outJson + offset, maxLen - offset, "%s%d", (s > 0 ? "," : ""), booked);
            }
            offset += snprintf(outJson + offset, maxLen - offset, "]");
        }
        offset += snprintf(outJson + offset, maxLen - offset, "]}");
        if (offset >= maxLen - 100) break;
    }

    offset += snprintf(outJson + offset, maxLen - offset, "],\"teachers\":[");
    int firstT = 1;
    for (int t = 0; t < tCount; t++) {
        if (strlen(teachers[t].id) == 0) continue;
        char escName[100];
        escape_json_string(teachers[t].name, escName, sizeof(escName));
        offset += snprintf(outJson + offset, maxLen - offset,
            "%s{\"id\":\"%s\",\"name\":\"%s\",\"days\":[",
            (!firstT ? "," : ""), teachers[t].id, escName);
        firstT = 0;

        for (int d = 0; d < DAYS; d++) {
            offset += snprintf(outJson + offset, maxLen - offset, "%s[", (d > 0 ? "," : ""));
            for (int s = 0; s < SLOTS; s++) {
                int booked = (teacherBusy[d][t] & (1u << s)) ? 1 : 0;
                offset += snprintf(outJson + offset, maxLen - offset, "%s%d", (s > 0 ? "," : ""), booked);
            }
            offset += snprintf(outJson + offset, maxLen - offset, "]");
        }
        offset += snprintf(outJson + offset, maxLen - offset, "]}");
        if (offset >= maxLen - 50) break;
    }

    offset += snprintf(outJson + offset, maxLen - offset, "]}");
    return 1;
}
