#ifndef SECURITY_H
#define SECURITY_H

#include <stddef.h>
#include <time.h>

#define SHA256_BLOCK_SIZE 32
#define HASH_HEX_LEN 65
#define SALT_LEN 17
#define TOKEN_LEN 33
#define MAX_SESSIONS 100
#define MAX_FAILED_ATTEMPTS 5
#define LOCKOUT_DURATION_SEC 900 /* 15 minutes lockout */
#define SESSION_TTL_SEC 86400    /* 24 hours */

/* Role Definitions */
typedef enum {
    ROLE_NONE = 0,
    ROLE_STUDENT,
    ROLE_TEACHER,
    ROLE_ADMIN
} UserRole;

/* Active Session Structure */
typedef struct {
    char token[TOKEN_LEN];
    char userId[32];
    char username[32];
    char name[64];
    UserRole role;
    char batchId[20]; /* For students */
    time_t expiresAt;
    int isActive;
} Session;

/* Brute-force Tracking Structure */
typedef struct {
    char identifier[64]; /* IP address or username */
    int failedAttempts;
    time_t lockUntil;
} LoginThrottle;

/* Cryptographic SHA-256 API (Pure C99 FIPS 180-4) */
typedef struct {
    unsigned char data[64];
    unsigned int datalen;
    unsigned long long bitlen;
    unsigned int state[8];
} SHA256_CTX;

void sha256_init(SHA256_CTX *ctx);
void sha256_update(SHA256_CTX *ctx, const unsigned char data[], size_t len);
void sha256_final(SHA256_CTX *ctx, unsigned char hash[]);

/* Password & Hash Utilities */
void generate_salt(char *saltBuffer, size_t length);
void hash_password(const char *password, const char *salt, char *outputHex);
int  verify_password(const char *password, const char *salt, const char *expectedHash);

/* Session & Token Management */
void init_security_manager(void);
void generate_token(char *tokenBuffer, size_t length);
Session* create_session(const char *userId, const char *username, const char *name, UserRole role, const char *batchId);
Session* validate_session(const char *token);
void revoke_session(const char *token);
void clean_expired_sessions(void);

/* Brute-force Defense */
int  is_account_locked(const char *identifier);
void record_failed_login(const char *identifier);
void record_successful_login(const char *identifier);

/* Role-Based Access Control (RBAC) */
const char* role_to_string(UserRole role);
UserRole    string_to_role(const char *str);
int         has_permission(UserRole userRole, UserRole requiredRole);

/* Input Sanitization & Validation */
int  validate_username(const char *username);
int  validate_safe_text(const char *input, size_t maxLen);

#endif /* SECURITY_H */
