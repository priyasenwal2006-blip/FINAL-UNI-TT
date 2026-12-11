#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include <sys/types.h>
#include <sys/stat.h>

#ifdef _WIN32
  #include <winsock2.h>
  #include <ws2tcpip.h>
  typedef int socklen_t;
  #define close closesocket
#else
  #include <unistd.h>
  #include <sys/socket.h>
  #include <netinet/in.h>
  #include <arpa/inet.h>
#endif

#include "server.h"
#include "timetable.h"
#include "db.h"
#include "security.h"
#include "dsa.h"

static ChangeQueue g_pendingQueue;

/* Extract JSON value for a string key: e.g. "key": "value" or "key": 123 */
static int extract_json_string(const char *json, const char *key, char *outVal, size_t maxLen) {
    if (!json || !key || !outVal || maxLen == 0) return 0;
    outVal[0] = '\0';

    char searchPattern[64];
    snprintf(searchPattern, sizeof(searchPattern), "\"%s\"", key);
    const char *pos = strstr(json, searchPattern);
    if (!pos) return 0;

    pos += strlen(searchPattern);
    while (*pos == ' ' || *pos == '\t' || *pos == ':') pos++;

    if (*pos == '"') {
        pos++;
        size_t idx = 0;
        while (*pos && *pos != '"' && idx < maxLen - 1) {
            if (*pos == '\\' && *(pos + 1)) pos++;
            outVal[idx++] = *pos++;
        }
        outVal[idx] = '\0';
        return 1;
    } else {
        /* Numeric or boolean */
        size_t idx = 0;
        while (*pos && *pos != ',' && *pos != '}' && *pos != ' ' && *pos != '\r' && *pos != '\n' && idx < maxLen - 1) {
            outVal[idx++] = *pos++;
        }
        outVal[idx] = '\0';
        return 1;
    }
}

static int extract_json_int(const char *json, const char *key, int defaultVal) {
    char buf[32];
    if (extract_json_string(json, key, buf, sizeof(buf))) {
        return atoi(buf);
    }
    return defaultVal;
}

static void send_response(int clientSocket, int statusCode, const char *statusText,
                          const char *contentType, const char *body, size_t bodyLen) {
    char headerBuf[1024];
    int headerLen = snprintf(headerBuf, sizeof(headerBuf),
        "HTTP/1.1 %d %s\r\n"
        "Content-Type: %s; charset=utf-8\r\n"
        "Content-Length: %zu\r\n"
        "Connection: close\r\n"
        "Access-Control-Allow-Origin: *\r\n"
        "Access-Control-Allow-Methods: GET, POST, DELETE, OPTIONS\r\n"
        "Access-Control-Allow-Headers: Content-Type, X-Session-Token\r\n"
        "X-Content-Type-Options: nosniff\r\n"
        "X-Frame-Options: SAMEORIGIN\r\n"
        "\r\n",
        statusCode, statusText, contentType, bodyLen);

    send(clientSocket, headerBuf, headerLen, 0);
    if (body && bodyLen > 0) {
        send(clientSocket, body, bodyLen, 0);
    }
}

static void send_json_response(int clientSocket, int statusCode, const char *jsonStr) {
    send_response(clientSocket, statusCode,
                  (statusCode == 200 ? "OK" : (statusCode == 400 ? "Bad Request" : (statusCode == 401 ? "Unauthorized" : (statusCode == 403 ? "Forbidden" : "Error")))),
                  "application/json", jsonStr, strlen(jsonStr));
}

static void send_static_file(int clientSocket, const char *filePath) {
    FILE *fp = fopen(filePath, "rb");
    if (!fp) {
        const char *notFound = "{\"error\":\"File not found\"}";
        send_json_response(clientSocket, 404, notFound);
        return;
    }

    fseek(fp, 0, SEEK_END);
    long fileSize = ftell(fp);
    fseek(fp, 0, SEEK_SET);

    const char *contentType = "text/plain";
    if (strstr(filePath, ".html")) contentType = "text/html";
    else if (strstr(filePath, ".css"))  contentType = "text/css";
    else if (strstr(filePath, ".js"))   contentType = "application/javascript";
    else if (strstr(filePath, ".json")) contentType = "application/json";
    else if (strstr(filePath, ".png"))  contentType = "image/png";
    else if (strstr(filePath, ".svg"))  contentType = "image/svg+xml";

    char headerBuf[1024];
    int headerLen = snprintf(headerBuf, sizeof(headerBuf),
        "HTTP/1.1 200 OK\r\n"
        "Content-Type: %s; charset=utf-8\r\n"
        "Content-Length: %ld\r\n"
        "Connection: close\r\n"
        "Cache-Control: no-cache\r\n"
        "\r\n",
        contentType, fileSize);

    send(clientSocket, headerBuf, headerLen, 0);

    char buffer[4096];
    size_t bytesRead;
    while ((bytesRead = fread(buffer, 1, sizeof(buffer), fp)) > 0) {
        send(clientSocket, buffer, bytesRead, 0);
    }
    fclose(fp);
}

static Session* authenticate_request(const char *headers) {
    const char *tokenHeader = strstr(headers, "X-Session-Token:");
    if (!tokenHeader) {
        tokenHeader = strstr(headers, "x-session-token:");
    }
    if (!tokenHeader) return NULL;

    tokenHeader += strlen("X-Session-Token:");
    while (*tokenHeader == ' ') tokenHeader++;

    char token[TOKEN_LEN];
    size_t i = 0;
    while (*tokenHeader && *tokenHeader != '\r' && *tokenHeader != '\n' && i < sizeof(token) - 1) {
        token[i++] = *tokenHeader++;
    }
    token[i] = '\0';

    return validate_session(token);
}

static void handle_client(int clientSocket, const char *webDir, const char *clientIp) {
    char buffer[BUFFER_SIZE];
    int bytesReceived = recv(clientSocket, buffer, sizeof(buffer) - 1, 0);
    if (bytesReceived <= 0) {
        close(clientSocket);
        return;
    }
    buffer[bytesReceived] = '\0';

    /* Parse HTTP Method, URL, and Headers */
    char method[16] = {0};
    char url[256] = {0};
    sscanf(buffer, "%15s %255s", method, url);

    /* Separate Headers and Body */
    char *body = strstr(buffer, "\r\n\r\n");
    if (body) {
        body += 4;
    } else {
        body = "";
    }

    /* CORS Preflight */
    if (strcmp(method, "OPTIONS") == 0) {
        send_response(clientSocket, 204, "No Content", "text/plain", "", 0);
        close(clientSocket);
        return;
    }

    Session *session = authenticate_request(buffer);

    /* Parse Query parameters if any */
    char pathOnly[256];
    char queryString[256] = {0};
    char *queryPos = strchr(url, '?');
    if (queryPos) {
        size_t pathLen = queryPos - url;
        strncpy(pathOnly, url, pathLen);
        pathOnly[pathLen] = '\0';
        strncpy(queryString, queryPos + 1, sizeof(queryString) - 1);
    } else {
        strncpy(pathOnly, url, sizeof(pathOnly) - 1);
    }

    /* -------------------------------------------------------------
     * REST API ROUTING
     * ------------------------------------------------------------- */

    /* 1. AUTHENTICATION: POST /api/auth/login */
    if (strcmp(method, "POST") == 0 && strcmp(pathOnly, "/api/auth/login") == 0) {
        char username[64], password[64];
        extract_json_string(body, "username", username, sizeof(username));
        extract_json_string(body, "password", password, sizeof(password));

        if (is_account_locked(username) || is_account_locked(clientIp)) {
            db_log_audit(username, "UNKNOWN", "LOGIN_BLOCKED", "Too many failed attempts; account temporarily locked", clientIp, "LOCKED");
            send_json_response(clientSocket, 403, "{\"success\":false,\"error\":\"Account locked due to multiple failed login attempts. Please try again after 15 minutes.\"}");
            close(clientSocket);
            return;
        }

        AuthUser authUser;
        if (db_authenticate_user(username, password, &authUser)) {
            record_successful_login(username);
            record_successful_login(clientIp);

            Session *newSession = create_session(authUser.id, authUser.username, authUser.name, authUser.role, authUser.batchId);
            if (newSession) {
                db_log_audit(authUser.id, role_to_string(authUser.role), "LOGIN", "Successful login", clientIp, "SUCCESS");
                char resp[512];
                snprintf(resp, sizeof(resp),
                    "{\"success\":true,\"token\":\"%s\",\"user\":{\"id\":\"%s\",\"username\":\"%s\",\"name\":\"%s\",\"role\":\"%s\",\"batchId\":\"%s\"}}",
                    newSession->token, authUser.id, authUser.username, authUser.name, role_to_string(authUser.role), authUser.batchId);
                send_json_response(clientSocket, 200, resp);
            } else {
                send_json_response(clientSocket, 500, "{\"success\":false,\"error\":\"Failed to create session\"}");
            }
        } else {
            record_failed_login(username);
            record_failed_login(clientIp);
            db_log_audit(username, "UNKNOWN", "LOGIN_FAILED", "Invalid credentials entered", clientIp, "FAILED");
            send_json_response(clientSocket, 401, "{\"success\":false,\"error\":\"Invalid username or password\"}");
        }
        close(clientSocket);
        return;
    }

    /* 2. AUTHENTICATION: POST /api/auth/logout */
    if (strcmp(method, "POST") == 0 && strcmp(pathOnly, "/api/auth/logout") == 0) {
        if (session) {
            db_log_audit(session->userId, role_to_string(session->role), "LOGOUT", "User logged out", clientIp, "SUCCESS");
            revoke_session(session->token);
        }
        send_json_response(clientSocket, 200, "{\"success\":true,\"message\":\"Logged out successfully\"}");
        close(clientSocket);
        return;
    }

    /* 3. CURRENT USER: GET /api/auth/me */
    if (strcmp(method, "GET") == 0 && strcmp(pathOnly, "/api/auth/me") == 0) {
        if (!session) {
            send_json_response(clientSocket, 401, "{\"authenticated\":false}");
        } else {
            char resp[512];
            snprintf(resp, sizeof(resp),
                "{\"authenticated\":true,\"user\":{\"id\":\"%s\",\"username\":\"%s\",\"name\":\"%s\",\"role\":\"%s\",\"batchId\":\"%s\"}}",
                session->userId, session->username, session->name, role_to_string(session->role), session->batchId);
            send_json_response(clientSocket, 200, resp);
        }
        close(clientSocket);
        return;
    }

    /* 4. MASTER CATALOG: GET /api/masters */
    if (strcmp(method, "GET") == 0 && strcmp(pathOnly, "/api/masters") == 0) {
        char *resp = (char *)malloc(65536);
        if (resp && db_get_masters_json(resp, 65536)) {
            send_json_response(clientSocket, 200, resp);
        } else {
            send_json_response(clientSocket, 500, "{\"error\":\"Failed to load masters\"}");
        }
        if (resp) free(resp);
        close(clientSocket);
        return;
    }

    /* 5. TIMETABLE: GET /api/timetable */
    if (strcmp(method, "GET") == 0 && strcmp(pathOnly, "/api/timetable") == 0) {
        char batchFilter[32] = {0};
        char teacherFilter[32] = {0};

        if (strlen(queryString) > 0) {
            char *bPos = strstr(queryString, "batch=");
            if (bPos) {
                sscanf(bPos + 6, "%31[^&]", batchFilter);
            }
            char *tPos = strstr(queryString, "teacher=");
            if (tPos) {
                sscanf(tPos + 8, "%31[^&]", teacherFilter);
            }
        }

        /* If logged in as student, force their batch filter */
        if (session && session->role == ROLE_STUDENT && strlen(session->batchId) > 0) {
            strncpy(batchFilter, session->batchId, sizeof(batchFilter) - 1);
        }

        char *resp = (char *)malloc(65536);
        if (resp && db_get_timetable_json(batchFilter, teacherFilter, resp, 65536)) {
            send_json_response(clientSocket, 200, resp);
        } else {
            send_json_response(clientSocket, 500, "{\"error\":\"Failed to fetch timetable\"}");
        }
        if (resp) free(resp);
        close(clientSocket);
        return;
    }

    /* 6. TIMETABLE: POST /api/timetable/schedule (Admin only) */
    if (strcmp(method, "POST") == 0 && strcmp(pathOnly, "/api/timetable/schedule") == 0) {
        if (!session || !has_permission(session->role, ROLE_ADMIN)) {
            send_json_response(clientSocket, 403, "{\"success\":false,\"error\":\"Access denied. Admin role required.\"}");
            close(clientSocket);
            return;
        }

        int day = extract_json_int(body, "day", -1);
        int slot = extract_json_int(body, "slot", -1);
        char batchId[32], subjCode[32], teacherId[32], roomId[32];
        extract_json_string(body, "batchId", batchId, sizeof(batchId));
        extract_json_string(body, "subjectCode", subjCode, sizeof(subjCode));
        extract_json_string(body, "teacherId", teacherId, sizeof(teacherId));
        extract_json_string(body, "roomId", roomId, sizeof(roomId));

        if (day < 0 || day >= DAYS || slot < 0 || slot >= SLOTS) {
            send_json_response(clientSocket, 400, "{\"success\":false,\"error\":\"Invalid day or slot index\"}");
            close(clientSocket);
            return;
        }

        /* Conflict Detection using Bitmask DSA */
        int rIdx = -1, tIdx = -1, bIdx = -1;
        for (int i = 0; i < ROOM_COUNT; i++) if (strcmp(rooms[i].id, roomId) == 0) { rIdx = i; break; }
        for (int i = 0; i < TEACHER_COUNT; i++) if (strcmp(teachers[i].id, teacherId) == 0) { tIdx = i; break; }
        for (int i = 0; i < BATCH_COUNT; i++) if (strcmp(batches[i].id, batchId) == 0) { bIdx = i; break; }

        if (rIdx >= 0 && tIdx >= 0 && bIdx >= 0) {
            if (isSlotBooked(day, slot, rIdx, tIdx, bIdx)) {
                /* Check if it's the exact same class slot being updated or a genuine clash */
                if (timetable[day][slot].roomIndex != rIdx || timetable[day][slot].teacherIndex != tIdx) {
                    char errBuf[256];
                    snprintf(errBuf, sizeof(errBuf),
                        "{\"success\":false,\"error\":\"[CLASH DETECTED via O(1) BITMASK] Room %s or Faculty %s is already occupied on %s Period %d!\"}",
                        roomId, teacherId, dayNames[day], slot + 1);
                    send_json_response(clientSocket, 409, errBuf);
                    close(clientSocket);
                    return;
                }
            }
        }

        if (db_schedule_class(day, slot, batchId, subjCode, teacherId, roomId)) {
            char auditDetails[128];
            snprintf(auditDetails, sizeof(auditDetails), "Scheduled %s on %s P%d in %s for %s", subjCode, dayNames[day], slot + 1, roomId, batchId);
            db_log_audit(session->userId, "ADMIN", "SCHEDULE_CLASS", auditDetails, clientIp, "SUCCESS");
            send_json_response(clientSocket, 200, "{\"success\":true,\"message\":\"Class scheduled successfully\"}");
        } else {
            send_json_response(clientSocket, 500, "{\"success\":false,\"error\":\"Database error while scheduling class\"}");
        }
        close(clientSocket);
        return;
    }

    /* 7. TIMETABLE: POST /api/timetable/cancel (Teacher or Admin) */
    if (strcmp(method, "POST") == 0 && strcmp(pathOnly, "/api/timetable/cancel") == 0) {
        if (!session || (session->role != ROLE_TEACHER && session->role != ROLE_ADMIN)) {
            send_json_response(clientSocket, 403, "{\"success\":false,\"error\":\"Access denied. Teacher or Admin role required.\"}");
            close(clientSocket);
            return;
        }

        int day = extract_json_int(body, "day", -1);
        int slot = extract_json_int(body, "slot", -1);
        char batchId[32], reason[128];
        extract_json_string(body, "batchId", batchId, sizeof(batchId));
        extract_json_string(body, "reason", reason, sizeof(reason));

        if (day < 0 || day >= DAYS || slot < 0 || slot >= SLOTS) {
            send_json_response(clientSocket, 400, "{\"success\":false,\"error\":\"Invalid day or slot\"}");
            close(clientSocket);
            return;
        }

        if (db_cancel_class(day, slot, batchId, reason)) {
            char auditDetails[160];
            snprintf(auditDetails, sizeof(auditDetails), "Cancelled class on %s P%d for batch %s. Reason: %s", dayNames[day], slot + 1, batchId, reason);
            db_log_audit(session->userId, role_to_string(session->role), "CANCEL_CLASS", auditDetails, clientIp, "SUCCESS");

            /* Broadcast announcement alert for students */
            char alertTitle[64], alertContent[256];
            snprintf(alertTitle, sizeof(alertTitle), "Class Cancellation: %s Period %d", dayNames[day], slot + 1);
            snprintf(alertContent, sizeof(alertContent), "The lecture on %s Period %d (%s) has been CANCELLED. Reason: %s", dayNames[day], slot + 1, batchId, reason);
            db_create_announcement(alertTitle, alertContent, role_to_string(session->role), session->name, "STUDENT");

            send_json_response(clientSocket, 200, "{\"success\":true,\"message\":\"Class cancelled and notice broadcasted\"}");
        } else {
            send_json_response(clientSocket, 500, "{\"success\":false,\"error\":\"Failed to cancel class\"}");
        }
        close(clientSocket);
        return;
    }

    /* 8. TIMETABLE: POST /api/timetable/substitute (Teacher or Admin) */
    if (strcmp(method, "POST") == 0 && strcmp(pathOnly, "/api/timetable/substitute") == 0) {
        if (!session || (session->role != ROLE_TEACHER && session->role != ROLE_ADMIN)) {
            send_json_response(clientSocket, 403, "{\"success\":false,\"error\":\"Access denied. Teacher or Admin role required.\"}");
            close(clientSocket);
            return;
        }

        int day = extract_json_int(body, "day", -1);
        int slot = extract_json_int(body, "slot", -1);
        char batchId[32], subTeacherId[32], note[128];
        extract_json_string(body, "batchId", batchId, sizeof(batchId));
        extract_json_string(body, "substituteTeacherId", subTeacherId, sizeof(subTeacherId));
        extract_json_string(body, "note", note, sizeof(note));

        if (db_assign_substitute(day, slot, batchId, subTeacherId, note)) {
            char auditDetails[160];
            snprintf(auditDetails, sizeof(auditDetails), "Assigned substitute %s on %s P%d for batch %s. Note: %s", subTeacherId, dayNames[day], slot + 1, batchId, note);
            db_log_audit(session->userId, role_to_string(session->role), "ASSIGN_SUBSTITUTE", auditDetails, clientIp, "SUCCESS");

            /* Broadcast announcement alert for students */
            char alertTitle[64], alertContent[256];
            snprintf(alertTitle, sizeof(alertTitle), "Substitute Teacher Assigned: %s Period %d", dayNames[day], slot + 1);
            snprintf(alertContent, sizeof(alertContent), "Substitute faculty (%s) will conduct the lecture on %s Period %d for %s. Instructions: %s",
                     subTeacherId, dayNames[day], slot + 1, batchId, note);
            db_create_announcement(alertTitle, alertContent, role_to_string(session->role), session->name, "STUDENT");

            send_json_response(clientSocket, 200, "{\"success\":true,\"message\":\"Substitute teacher assigned successfully\"}");
        } else {
            send_json_response(clientSocket, 500, "{\"success\":false,\"error\":\"Failed to assign substitute\"}");
        }
        close(clientSocket);
        return;
    }

    /* 9. TIMETABLE: POST /api/timetable/restore */
    if (strcmp(method, "POST") == 0 && strcmp(pathOnly, "/api/timetable/restore") == 0) {
        if (!session || (session->role != ROLE_TEACHER && session->role != ROLE_ADMIN)) {
            send_json_response(clientSocket, 403, "{\"success\":false,\"error\":\"Access denied\"}");
            close(clientSocket);
            return;
        }

        int day = extract_json_int(body, "day", -1);
        int slot = extract_json_int(body, "slot", -1);
        char batchId[32];
        extract_json_string(body, "batchId", batchId, sizeof(batchId));

        if (db_restore_class(day, slot, batchId)) {
            db_log_audit(session->userId, role_to_string(session->role), "RESTORE_CLASS", "Restored class to normal", clientIp, "SUCCESS");
            send_json_response(clientSocket, 200, "{\"success\":true,\"message\":\"Class restored to regular schedule\"}");
        } else {
            send_json_response(clientSocket, 500, "{\"success\":false,\"error\":\"Failed to restore class\"}");
        }
        close(clientSocket);
        return;
    }

    /* 10. TIMETABLE: DELETE /api/timetable/slot */
    if (strcmp(method, "DELETE") == 0 && strcmp(pathOnly, "/api/timetable/slot") == 0) {
        if (!session || !has_permission(session->role, ROLE_ADMIN)) {
            send_json_response(clientSocket, 403, "{\"success\":false,\"error\":\"Access denied. Admin required.\"}");
            close(clientSocket);
            return;
        }

        int day = extract_json_int(body, "day", -1);
        int slot = extract_json_int(body, "slot", -1);
        char batchId[32];
        extract_json_string(body, "batchId", batchId, sizeof(batchId));

        if (db_delete_class(day, slot, batchId)) {
            db_log_audit(session->userId, "ADMIN", "DELETE_CLASS", "Removed slot booking", clientIp, "SUCCESS");
            send_json_response(clientSocket, 200, "{\"success\":true,\"message\":\"Slot removed successfully\"}");
        } else {
            send_json_response(clientSocket, 500, "{\"success\":false,\"error\":\"Failed to delete slot\"}");
        }
        close(clientSocket);
        return;
    }

    /* 11. TIMETABLE: POST /api/timetable/autogen */
    if (strcmp(method, "POST") == 0 && strcmp(pathOnly, "/api/timetable/autogen") == 0) {
        if (!session || !has_permission(session->role, ROLE_ADMIN)) {
            send_json_response(clientSocket, 403, "{\"success\":false,\"error\":\"Access denied. Admin required.\"}");
            close(clientSocket);
            return;
        }

        if (db_auto_generate_schedule()) {
            db_log_audit(session->userId, "ADMIN", "AUTO_GENERATE_SCHEDULE", "Executed constraint solver auto-scheduler", clientIp, "SUCCESS");
            send_json_response(clientSocket, 200, "{\"success\":true,\"message\":\"Balanced university schedule auto-generated!\"}");
        } else {
            send_json_response(clientSocket, 500, "{\"success\":false,\"error\":\"Auto-generation failed\"}");
        }
        close(clientSocket);
        return;
    }

    /* 12. EXPORT: GET /api/timetable/export */
    if (strcmp(method, "GET") == 0 && strcmp(pathOnly, "/api/timetable/export") == 0) {
        exportTimetableToFile("timetable.txt");
        if (session) {
            db_log_audit(session->userId, role_to_string(session->role), "EXPORT_TIMETABLE", "Exported timetable.txt report", clientIp, "SUCCESS");
        }
        send_static_file(clientSocket, "timetable.txt");
        close(clientSocket);
        return;
    }

    /* 13. STATS: GET /api/stats */
    if (strcmp(method, "GET") == 0 && strcmp(pathOnly, "/api/stats") == 0) {
        char resp[512];
        if (db_get_stats_json(resp, sizeof(resp))) {
            send_json_response(clientSocket, 200, resp);
        } else {
            send_json_response(clientSocket, 500, "{\"error\":\"Failed to calculate stats\"}");
        }
        close(clientSocket);
        return;
    }

    /* 14. ANNOUNCEMENTS: GET & POST /api/announcements */
    if (strcmp(pathOnly, "/api/announcements") == 0) {
        if (strcmp(method, "GET") == 0) {
            const char *roleFilter = (session ? role_to_string(session->role) : "ALL");
            char *resp = (char *)malloc(16384);
            if (resp && db_get_announcements_json(roleFilter, resp, 16384)) {
                send_json_response(clientSocket, 200, resp);
            } else {
                send_json_response(clientSocket, 500, "{\"error\":\"Failed to fetch announcements\"}");
            }
            if (resp) free(resp);
        } else if (strcmp(method, "POST") == 0) {
            if (!session || !has_permission(session->role, ROLE_ADMIN)) {
                send_json_response(clientSocket, 403, "{\"success\":false,\"error\":\"Admin role required to publish notices\"}");
                close(clientSocket);
                return;
            }
            char title[128], content[512], targetRole[32];
            extract_json_string(body, "title", title, sizeof(title));
            extract_json_string(body, "content", content, sizeof(content));
            extract_json_string(body, "targetRole", targetRole, sizeof(targetRole));

            if (db_create_announcement(title, content, "ADMIN", session->name, targetRole)) {
                db_log_audit(session->userId, "ADMIN", "PUBLISH_ANNOUNCEMENT", title, clientIp, "SUCCESS");
                send_json_response(clientSocket, 200, "{\"success\":true,\"message\":\"Notice published successfully\"}");
            } else {
                send_json_response(clientSocket, 500, "{\"success\":false,\"error\":\"Failed to publish notice\"}");
            }
        }
        close(clientSocket);
        return;
    }

    /* 15. AUDIT LOGS: GET /api/audit-logs (Admin only) */
    if (strcmp(method, "GET") == 0 && strcmp(pathOnly, "/api/audit-logs") == 0) {
        if (!session || !has_permission(session->role, ROLE_ADMIN)) {
            send_json_response(clientSocket, 403, "{\"error\":\"Access denied. Admin required.\"}");
            close(clientSocket);
            return;
        }

        char *resp = (char *)malloc(32768);
        if (resp && db_get_audit_logs_json(resp, 32768)) {
            send_json_response(clientSocket, 200, resp);
        } else {
            send_json_response(clientSocket, 500, "{\"error\":\"Failed to fetch audit logs\"}");
        }
        if (resp) free(resp);
        close(clientSocket);
        return;
    }

    /* 16. AVAILABILITY MATRIX: GET /api/availability */
    if (strcmp(method, "GET") == 0 && strcmp(pathOnly, "/api/availability") == 0) {
        char *resp = (char *)malloc(65536);
        if (resp && db_get_availability_json(resp, 65536)) {
            send_json_response(clientSocket, 200, resp);
        } else {
            send_json_response(clientSocket, 500, "{\"error\":\"Failed to fetch availability matrix\"}");
        }
        if (resp) free(resp);
        close(clientSocket);
        return;
    }

    /* 17. STATIC FILE SERVING */
    char fullFilePath[512];
    if (strcmp(pathOnly, "/") == 0 || strcmp(pathOnly, "/index.html") == 0) {
        snprintf(fullFilePath, sizeof(fullFilePath), "%s/index.html", webDir);
        FILE *check = fopen(fullFilePath, "r");
        if (!check) {
            /* Fallback to root index.html */
            snprintf(fullFilePath, sizeof(fullFilePath), "index.html");
        } else {
            fclose(check);
        }
    } else {
        snprintf(fullFilePath, sizeof(fullFilePath), "%s%s", webDir, pathOnly);
        FILE *check = fopen(fullFilePath, "r");
        if (!check) {
            /* Try root without webDir */
            snprintf(fullFilePath, sizeof(fullFilePath), ".%s", pathOnly);
        } else {
            fclose(check);
        }
    }

    send_static_file(clientSocket, fullFilePath);
    close(clientSocket);
}

int start_web_server(int port, const char *webDir) {
#ifdef _WIN32
    WSADATA wsaData;
    WSAStartup(MAKEWORD(2, 2), &wsaData);
#endif

    initQueue(&g_pendingQueue);

    int serverSocket = socket(AF_INET, SOCK_STREAM, 0);
    if (serverSocket < 0) {
        perror("[SERVER ERROR] Socket creation failed");
        return 0;
    }

    int opt = 1;
#ifndef _WIN32
    setsockopt(serverSocket, SOL_SOCKET, SO_REUSEADDR, &opt, sizeof(opt));
#endif

    struct sockaddr_in serverAddr;
    memset(&serverAddr, 0, sizeof(serverAddr));
    serverAddr.sin_family = AF_INET;
    serverAddr.sin_addr.s_addr = INADDR_ANY;
    serverAddr.sin_port = htons(port);

    if (bind(serverSocket, (struct sockaddr *)&serverAddr, sizeof(serverAddr)) < 0) {
        perror("[SERVER ERROR] Port binding failed");
        close(serverSocket);
        return 0;
    }

    if (listen(serverSocket, 20) < 0) {
        perror("[SERVER ERROR] Listen failed");
        close(serverSocket);
        return 0;
    }

    printf("\n=======================================================\n");
    printf("  🌐 UNIPLAN WEB APPLICATION SERVER ACTIVE (PURE C)    \n");
    printf("=======================================================\n");
    printf("  Port: %d\n", port);
    printf("  URL : http://localhost:%d\n", port);
    printf("  Web Root: %s\n", webDir);
    printf("  SQLite DB: timetable.db\n");
    printf("-------------------------------------------------------\n");
    printf("  Press Ctrl+C to terminate the server.\n\n");

    while (1) {
        struct sockaddr_in clientAddr;
        socklen_t clientLen = sizeof(clientAddr);
        int clientSocket = accept(serverSocket, (struct sockaddr *)&clientAddr, &clientLen);
        if (clientSocket < 0) {
            continue;
        }

        char clientIp[INET_ADDRSTRLEN] = "127.0.0.1";
        inet_ntop(AF_INET, &(clientAddr.sin_addr), clientIp, INET_ADDRSTRLEN);

        handle_client(clientSocket, webDir, clientIp);
    }

#ifdef _WIN32
    WSACleanup();
#endif
    return 1;
}
