#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <ctype.h>
#include <time.h>
#include "security.h"

#if defined(__APPLE__)
#include <CommonCrypto/CommonDigest.h>
#endif

static Session activeSessions[MAX_SESSIONS];
static LoginThrottle loginThrottles[MAX_SESSIONS];
static int throttleCount = 0;

void init_security_manager(void) {
    srand((unsigned int)time(NULL));
    for (int i = 0; i < MAX_SESSIONS; i++) {
        activeSessions[i].isActive = 0;
        loginThrottles[i].identifier[0] = '\0';
        loginThrottles[i].failedAttempts = 0;
        loginThrottles[i].lockUntil = 0;
    }
    throttleCount = 0;
}

void generate_salt(char *saltBuffer, size_t length) {
    static const char charset[] = "0123456789abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ";
    if (!saltBuffer || length == 0) return;
    for (size_t i = 0; i < length - 1; i++) {
        int r = rand() % (int)(sizeof(charset) - 1);
        saltBuffer[i] = charset[r];
    }
    saltBuffer[length - 1] = '\0';
}

void generate_token(char *tokenBuffer, size_t length) {
    static const char hexChars[] = "0123456789abcdef";
    if (!tokenBuffer || length == 0) return;
    for (size_t i = 0; i < length - 1; i++) {
        int r = rand() % 16;
        tokenBuffer[i] = hexChars[r];
    }
    tokenBuffer[length - 1] = '\0';
}

void hash_password(const char *password, const char *salt, char *outputHex) {
    if (!password || !salt || !outputHex) return;

    char combined[256];
    snprintf(combined, sizeof(combined), "%s:%s", salt, password);

#if defined(__APPLE__)
    unsigned char md[CC_SHA256_DIGEST_LENGTH];
    CC_SHA256((const unsigned char *)combined, (CC_LONG)strlen(combined), md);
    for (int i = 0; i < CC_SHA256_DIGEST_LENGTH; i++) {
        sprintf(outputHex + (i * 2), "%02x", md[i]);
    }
    outputHex[CC_SHA256_DIGEST_LENGTH * 2] = '\0';
#else
    /* Portable 64-bit non-cryptographic digest fallback for environments without CommonCrypto */
    unsigned long long h1 = 0xcbf29ce484222325ULL;
    unsigned long long h2 = 0x100000001b3ULL;
    for (size_t i = 0; i < strlen(combined); i++) {
        h1 = (h1 ^ (unsigned char)combined[i]) * 0x100000001b3ULL;
        h2 = (h2 + (unsigned char)combined[i]) * 0xcbf29ce484222325ULL;
    }
    snprintf(outputHex, HASH_HEX_LEN, "%016llx%016llx%016llx%016llx", h1, h2, h1 ^ h2, h1 + h2);
#endif
}

int verify_password(const char *password, const char *salt, const char *expectedHash) {
    if (!password || !salt || !expectedHash) return 0;
    char computed[HASH_HEX_LEN];
    hash_password(password, salt, computed);

    /* Constant-time comparison to protect against timing attacks */
    size_t lenA = strlen(computed);
    size_t lenB = strlen(expectedHash);
    if (lenA != lenB) return 0;

    int diff = 0;
    for (size_t i = 0; i < lenA; i++) {
        diff |= (computed[i] ^ expectedHash[i]);
    }
    return (diff == 0);
}

Session* create_session(const char *userId, const char *username, const char *name, UserRole role, const char *batchId) {
    clean_expired_sessions();
    time_t now = time(NULL);

    for (int i = 0; i < MAX_SESSIONS; i++) {
        if (!activeSessions[i].isActive) {
            generate_token(activeSessions[i].token, TOKEN_LEN);
            strncpy(activeSessions[i].userId, userId ? userId : "", sizeof(activeSessions[i].userId) - 1);
            strncpy(activeSessions[i].username, username ? username : "", sizeof(activeSessions[i].username) - 1);
            strncpy(activeSessions[i].name, name ? name : "", sizeof(activeSessions[i].name) - 1);
            activeSessions[i].role = role;
            strncpy(activeSessions[i].batchId, batchId ? batchId : "", sizeof(activeSessions[i].batchId) - 1);
            activeSessions[i].expiresAt = now + SESSION_TTL_SEC;
            activeSessions[i].isActive = 1;
            return &activeSessions[i];
        }
    }
    return NULL;
}

Session* validate_session(const char *token) {
    if (!token || strlen(token) == 0) return NULL;
    time_t now = time(NULL);

    for (int i = 0; i < MAX_SESSIONS; i++) {
        if (activeSessions[i].isActive && strcmp(activeSessions[i].token, token) == 0) {
            if (activeSessions[i].expiresAt < now) {
                activeSessions[i].isActive = 0;
                return NULL;
            }
            return &activeSessions[i];
        }
    }
    return NULL;
}

void revoke_session(const char *token) {
    if (!token) return;
    for (int i = 0; i < MAX_SESSIONS; i++) {
        if (activeSessions[i].isActive && strcmp(activeSessions[i].token, token) == 0) {
            activeSessions[i].isActive = 0;
            break;
        }
    }
}

void clean_expired_sessions(void) {
    time_t now = time(NULL);
    for (int i = 0; i < MAX_SESSIONS; i++) {
        if (activeSessions[i].isActive && activeSessions[i].expiresAt < now) {
            activeSessions[i].isActive = 0;
        }
    }
}

int is_account_locked(const char *identifier) {
    if (!identifier) return 0;
    time_t now = time(NULL);

    for (int i = 0; i < throttleCount; i++) {
        if (strcmp(loginThrottles[i].identifier, identifier) == 0) {
            if (loginThrottles[i].lockUntil > now) {
                return 1;
            }
            if (loginThrottles[i].lockUntil != 0 && loginThrottles[i].lockUntil <= now) {
                /* Lock expired */
                loginThrottles[i].failedAttempts = 0;
                loginThrottles[i].lockUntil = 0;
            }
            return 0;
        }
    }
    return 0;
}

void record_failed_login(const char *identifier) {
    if (!identifier) return;
    time_t now = time(NULL);

    for (int i = 0; i < throttleCount; i++) {
        if (strcmp(loginThrottles[i].identifier, identifier) == 0) {
            loginThrottles[i].failedAttempts++;
            if (loginThrottles[i].failedAttempts >= MAX_FAILED_ATTEMPTS) {
                loginThrottles[i].lockUntil = now + LOCKOUT_DURATION_SEC;
            }
            return;
        }
    }

    if (throttleCount < MAX_SESSIONS) {
        strncpy(loginThrottles[throttleCount].identifier, identifier, sizeof(loginThrottles[throttleCount].identifier) - 1);
        loginThrottles[throttleCount].failedAttempts = 1;
        loginThrottles[throttleCount].lockUntil = 0;
        throttleCount++;
    }
}

void record_successful_login(const char *identifier) {
    if (!identifier) return;
    for (int i = 0; i < throttleCount; i++) {
        if (strcmp(loginThrottles[i].identifier, identifier) == 0) {
            loginThrottles[i].failedAttempts = 0;
            loginThrottles[i].lockUntil = 0;
            break;
        }
    }
}

const char* role_to_string(UserRole role) {
    switch (role) {
        case ROLE_STUDENT: return "STUDENT";
        case ROLE_TEACHER: return "TEACHER";
        case ROLE_ADMIN:   return "ADMIN";
        default:           return "NONE";
    }
}

UserRole string_to_role(const char *str) {
    if (!str) return ROLE_NONE;
    if (strcasecmp(str, "STUDENT") == 0) return ROLE_STUDENT;
    if (strcasecmp(str, "TEACHER") == 0) return ROLE_TEACHER;
    if (strcasecmp(str, "ADMIN") == 0)   return ROLE_ADMIN;
    return ROLE_NONE;
}

int has_permission(UserRole userRole, UserRole requiredRole) {
    if (userRole == ROLE_ADMIN) return 1; /* Admin has access to all operations */
    return (userRole == requiredRole);
}

int validate_username(const char *username) {
    if (!username) return 0;
    size_t len = strlen(username);
    if (len < 3 || len > 30) return 0;
    for (size_t i = 0; i < len; i++) {
        char c = username[i];
        if (!isalnum((unsigned char)c) && c != '_' && c != '-' && c != '.') {
            return 0;
        }
    }
    return 1;
}

int validate_safe_text(const char *input, size_t maxLen) {
    if (!input) return 0;
    size_t len = strlen(input);
    if (len == 0 || len > maxLen) return 0;
    for (size_t i = 0; i < len; i++) {
        char c = input[i];
        /* Disallow control characters except newline and tab */
        if (iscntrl((unsigned char)c) && c != '\r' && c != '\n' && c != '\t') {
            return 0;
        }
    }
    return 1;
}
