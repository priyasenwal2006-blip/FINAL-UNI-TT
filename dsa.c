#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <time.h>
#include "dsa.h"

/* -------------------------------------------------------------
 * 1. QUEUE IMPLEMENTATION (FIFO)
 * ------------------------------------------------------------- */

void initQueue(ChangeQueue *q) {
    if (!q) return;
    q->front = NULL;
    q->rear = NULL;
    q->count = 0;
}

int isQueueEmpty(const ChangeQueue *q) {
    return (!q || q->count == 0);
}

void enqueueRequest(ChangeQueue *q, int id, ChangeRequestType type, int day, int slot,
                    const char *batchId, const char *subj, const char *teacher,
                    const char *subTeacher, const char *reason) {
    if (!q) return;

    ChangeRequestNode *newNode = (ChangeRequestNode *)malloc(sizeof(ChangeRequestNode));
    if (!newNode) return;

    newNode->id = id;
    newNode->type = type;
    newNode->day = day;
    newNode->slot = slot;
    strncpy(newNode->batchId, batchId ? batchId : "", sizeof(newNode->batchId) - 1);
    newNode->batchId[sizeof(newNode->batchId) - 1] = '\0';

    strncpy(newNode->subjectCode, subj ? subj : "", sizeof(newNode->subjectCode) - 1);
    newNode->subjectCode[sizeof(newNode->subjectCode) - 1] = '\0';

    strncpy(newNode->teacherId, teacher ? teacher : "", sizeof(newNode->teacherId) - 1);
    newNode->teacherId[sizeof(newNode->teacherId) - 1] = '\0';

    strncpy(newNode->substituteTeacherId, subTeacher ? subTeacher : "", sizeof(newNode->substituteTeacherId) - 1);
    newNode->substituteTeacherId[sizeof(newNode->substituteTeacherId) - 1] = '\0';

    strncpy(newNode->noteOrReason, reason ? reason : "", sizeof(newNode->noteOrReason) - 1);
    newNode->noteOrReason[sizeof(newNode->noteOrReason) - 1] = '\0';

    newNode->timestamp = (long)time(NULL);
    newNode->next = NULL;

    if (q->rear == NULL) {
        q->front = newNode;
        q->rear = newNode;
    } else {
        q->rear->next = newNode;
        q->rear = newNode;
    }
    q->count++;
}

int dequeueRequest(ChangeQueue *q, ChangeRequestNode *outNode) {
    if (!q || isQueueEmpty(q)) return 0;

    ChangeRequestNode *temp = q->front;
    if (outNode) {
        *outNode = *temp;
        outNode->next = NULL;
    }

    q->front = q->front->next;
    if (q->front == NULL) {
        q->rear = NULL;
    }
    free(temp);
    q->count--;
    return 1;
}

void clearQueue(ChangeQueue *q) {
    if (!q) return;
    ChangeRequestNode *curr = q->front;
    while (curr) {
        ChangeRequestNode *nxt = curr->next;
        free(curr);
        curr = nxt;
    }
    q->front = NULL;
    q->rear = NULL;
    q->count = 0;
}

/* -------------------------------------------------------------
 * 2. LINKED LIST IMPLEMENTATION (Dynamic Prepend Feed)
 * ------------------------------------------------------------- */

void initAnnouncementList(AnnouncementList *list) {
    if (!list) return;
    list->head = NULL;
    list->count = 0;
}

void prependAnnouncement(AnnouncementList *list, int id, const char *title,
                         const char *content, const char *author,
                         const char *targetRole, const char *createdAt) {
    if (!list) return;

    AnnouncementNode *node = (AnnouncementNode *)malloc(sizeof(AnnouncementNode));
    if (!node) return;

    node->id = id;
    strncpy(node->title, title ? title : "", sizeof(node->title) - 1);
    node->title[sizeof(node->title) - 1] = '\0';

    strncpy(node->content, content ? content : "", sizeof(node->content) - 1);
    node->content[sizeof(node->content) - 1] = '\0';

    strncpy(node->author, author ? author : "", sizeof(node->author) - 1);
    node->author[sizeof(node->author) - 1] = '\0';

    strncpy(node->targetRole, targetRole ? targetRole : "ALL", sizeof(node->targetRole) - 1);
    node->targetRole[sizeof(node->targetRole) - 1] = '\0';

    strncpy(node->createdAt, createdAt ? createdAt : "", sizeof(node->createdAt) - 1);
    node->createdAt[sizeof(node->createdAt) - 1] = '\0';

    node->next = list->head;
    list->head = node;
    list->count++;
}

void clearAnnouncementList(AnnouncementList *list) {
    if (!list) return;
    AnnouncementNode *curr = list->head;
    while (curr) {
        AnnouncementNode *nxt = curr->next;
        free(curr);
        curr = nxt;
    }
    list->head = NULL;
    list->count = 0;
}

/* -------------------------------------------------------------
 * 3. SEARCHING & SORTING ALGORITHMS
 * ------------------------------------------------------------- */

/* Binary Search: assumes sortedCodes is sorted lexicographically */
int binarySearchSubjectCode(const char *sortedCodes[], int count, const char *targetCode) {
    if (!sortedCodes || !targetCode) return -1;
    int low = 0;
    int high = count - 1;

    while (low <= high) {
        int mid = low + (high - low) / 2;
        int cmp = strcmp(sortedCodes[mid], targetCode);
        if (cmp == 0) {
            return mid;
        } else if (cmp < 0) {
            low = mid + 1;
        } else {
            high = mid - 1;
        }
    }
    return -1;
}

/* Bubble/Insertion Sort: sorts faculty workload descending */
void sortWorkloadDescending(TeacherWorkload list[], int n) {
    if (!list || n <= 1) return;
    for (int i = 0; i < n - 1; i++) {
        for (int j = 0; j < n - i - 1; j++) {
            if (list[j].assignedSlots < list[j + 1].assignedSlots) {
                TeacherWorkload temp = list[j];
                list[j] = list[j + 1];
                list[j + 1] = temp;
            }
        }
    }
}
