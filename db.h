#ifndef DB_H
#define DB_H

#include <sqlite3.h>
#include "security.h"
#include "dsa.h"

/* Structure to hold user profile upon authentication */
typedef struct {
    char id[32];
    char username[32];
    char name[64];
    UserRole role;
    char batchId[20]; /* Valid for students */
} AuthUser;

/* Database Lifecycle */
int  init_database(const char *dbPath);
void close_database(void);
int  seed_database_if_empty(void);

/* Database <-> C In-Memory Grid Synchronization */
int  db_sync_from_c_grid(void);
int  db_sync_to_c_grid(void);

/* User Management & Authentication (Prepared Statements) */
int  db_authenticate_user(const char *username, const char *password, AuthUser *outUser);
int  db_create_user(const char *id, const char *username, const char *rawPassword,
                    const char *name, UserRole role, const char *batchOrDept);

/* Timetable Operations (Safe Parameterized Queries) */
int  db_schedule_class(int day, int slot, const char *batchId, const char *subjCode,
                       const char *teacherId, const char *roomId);
int  db_cancel_class(int day, int slot, const char *batchId, const char *reason);
int  db_assign_substitute(int day, int slot, const char *batchId,
                          const char *subTeacherId, const char *note);
int  db_restore_class(int day, int slot, const char *batchId);
int  db_delete_class(int day, int slot, const char *batchId);
int  db_auto_generate_schedule(void);

/* JSON Serializers for REST API */
int  db_get_timetable_json(const char *batchFilter, const char *teacherFilter,
                           char *outJson, size_t maxLen);
int  db_get_masters_json(char *outJson, size_t maxLen);
int  db_get_stats_json(char *outJson, size_t maxLen);
int  db_get_announcements_json(const char *roleFilter, char *outJson, size_t maxLen);
int  db_create_announcement(const char *title, const char *content,
                            const char *authorRole, const char *authorName,
                            const char *targetRole);
int  db_get_audit_logs_json(char *outJson, size_t maxLen);
void db_log_audit(const char *userId, const char *role, const char *action,
                  const char *details, const char *ipAddress, const char *status);
int  db_get_availability_json(char *outJson, size_t maxLen);

#endif /* DB_H */
