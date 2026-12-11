#ifndef DSA_H
#define DSA_H

#include <stddef.h>

/* -------------------------------------------------------------
 * 1. QUEUE DATA STRUCTURE: Pending Timetable Change Requests
 * Used when a teacher submits a class cancellation or substitution
 * request that enters a FIFO queue for admin review/approval.
 * ------------------------------------------------------------- */

typedef enum {
    REQ_CANCEL = 1,
    REQ_SUBSTITUTE = 2
} ChangeRequestType;

typedef struct ChangeRequestNode {
    int id;
    ChangeRequestType type;
    int day;
    int slot;
    char batchId[20];
    char subjectCode[20];
    char teacherId[20];
    char substituteTeacherId[20];
    char noteOrReason[120];
    long timestamp;
    struct ChangeRequestNode *next;
} ChangeRequestNode;

typedef struct {
    ChangeRequestNode *front;
    ChangeRequestNode *rear;
    int count;
} ChangeQueue;

void initQueue(ChangeQueue *q);
int isQueueEmpty(const ChangeQueue *q);
void enqueueRequest(ChangeQueue *q, int id, ChangeRequestType type, int day, int slot,
                    const char *batchId, const char *subj, const char *teacher,
                    const char *subTeacher, const char *reason);
int dequeueRequest(ChangeQueue *q, ChangeRequestNode *outNode);
void clearQueue(ChangeQueue *q);

/* -------------------------------------------------------------
 * 2. LINKED LIST DATA STRUCTURE: Dynamic Announcements & Logs
 * Singly-linked list with fast prepend for latest-first feeds.
 * ------------------------------------------------------------- */

typedef struct AnnouncementNode {
    int id;
    char title[100];
    char content[256];
    char author[50];
    char targetRole[20]; /* "ALL", "STUDENT", "TEACHER" */
    char createdAt[30];
    struct AnnouncementNode *next;
} AnnouncementNode;

typedef struct {
    AnnouncementNode *head;
    int count;
} AnnouncementList;

void initAnnouncementList(AnnouncementList *list);
void prependAnnouncement(AnnouncementList *list, int id, const char *title,
                         const char *content, const char *author,
                         const char *targetRole, const char *createdAt);
void clearAnnouncementList(AnnouncementList *list);

/* -------------------------------------------------------------
 * 3. SEARCHING & SORTING ALGORITHMS
 * - Binary search on lexicographically sorted subject codes
 * - QuickSort/BubbleSort for faculty workload ranking
 * ------------------------------------------------------------- */

typedef struct {
    char teacherId[20];
    char teacherName[50];
    int assignedSlots;
} TeacherWorkload;

int binarySearchSubjectCode(const char *sortedCodes[], int count, const char *targetCode);
void sortWorkloadDescending(TeacherWorkload list[], int n);

#endif /* DSA_H */
