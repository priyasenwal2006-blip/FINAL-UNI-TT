# 🎓 UniPlan Pro — University Timetable Planner
### C-Based DSA Project with Relational Database Integration and Cybersecurity

[![Language](https://img.shields.io/badge/Language-C99-blue.svg)](https://en.wikipedia.org/wiki/C99)
[![Database](https://img.shields.io/badge/Database-SQLite3%20Normalized-lightgrey.svg)](https://www.sqlite.org/)
[![Algorithm](https://img.shields.io/badge/Algorithm-O(1)%20Bitmask%20Clash%20Detection-brightgreen.svg)](#-dsa-implementation)
[![Security](https://img.shields.io/badge/Security-Salted%20SHA--256%20%7C%20RBAC-red.svg)](#-cybersecurity-architecture)
[![License](https://img.shields.io/badge/License-MIT-orange.svg)](#-license)

**UniPlan Pro** is an academic scheduling and university management system that integrates an **$\mathcal{O}(1)$ Bitmask Collision Engine in pure C99**, **SQLite Relational Database Persistence**, **Cybersecurity Defenses (Salted SHA-256, Session TTL, RBAC, Rate-Limiting, Audit Trails)**, and a clean, responsive academic web dashboard across **21 distinct venues** (12 Classrooms, 6 Specialized Labs, 3 Lecture Theatres).

> **Academic Architecture Note:**
> To adhere strictly to core computer science fundamentals, this project introduces **zero external frameworks** (no Node.js, Python, PHP, or React). The backend is written in **100% standard C99**, using POSIX/Winsock sockets to serve REST API endpoints and static assets directly to a lightweight HTML5, CSS3, and Vanilla JavaScript frontend.

---

## 🏛️ System Architecture

```
┌─────────────────────────────────────────────────────────────────────────────┐
│                       VANILLA FRONTEND (HTML5 / CSS3 / JS)                  │
│  - Palette: Slate Navy (#263C55), Light Blue (#E8EEF5), Gold (#D6A65D)      │
│  - Dashboards: Student (View/Alerts), Teacher (Workload/Cancel), Admin (CRUD)│
└──────────────────────────────────────┬──────────────────────────────────────┘
                                       │ HTTP / REST (Fetch API + Session Token)
┌──────────────────────────────────────▼──────────────────────────────────────┐
│                        C BACKEND SERVER (Pure C99)                          │
│  ├── Built-in Micro HTTP Server (Sockets, non-blocking / multithreaded)     │
│  ├── Cybersecurity Engine (Salted SHA-256, Session TTL, RBAC, Rate-Limit)   │
│  ├── DSA Core:                                                              │
│  │   ├── O(1) Bitmask Collision Matrix: roomBusy[6][21], teacherBusy[6][8]  │
│  │   ├── FIFO Change Request Queue (Pending Cancellation & Proxy Approval)  │
│  │   ├── Singly Linked List (Prepend Notification Feed)                     │
│  │   └── Binary Search (O(log N) Subject Catalog) & Workload Sorting        │
│  └── SQLite Database Connector (sqlite3.h prepared statements)              │
└──────────────────────────────────────┬──────────────────────────────────────┘
                                       │ Parameterized SQL Statements
┌──────────────────────────────────────▼──────────────────────────────────────┐
│                        RELATIONAL DATABASE (SQLite)                         │
│  - Admins, Teachers, Students, Batches, Subjects, Classrooms                │
│  - Timetable, Announcements, Audit_Logs, Sessions, Login_Attempts           │
└─────────────────────────────────────────────────────────────────────────────┘
```

---

## 🧠 DSA (Data Structures & Algorithms) Implementation

1. **$\mathcal{O}(1)$ Bitmask Collision Engine**:
   - Each time slot $s \in [0, 3]$ on day $d \in [0, 5]$ is mapped to bit $(1u \ll s)$.
   - Room, faculty, and batch availability queries run in $O(1)$ constant time via bitwise OR:
     ```c
     int isSlotBooked(int day, int slot, int roomIdx, int teachIdx, int batchIdx) {
         unsigned int mask = (1u << slot);
         return (roomBusy[day][roomIdx]     & mask) ||
                (teacherBusy[day][teachIdx] & mask) ||
                (batchBusy[day][batchIdx]   & mask);
     }
     ```
2. **FIFO Change Request Queue (`ChangeQueue`)**:
   - Maintains pending teacher cancellation and proxy faculty assignments waiting for administrative review.
   - Operates in $O(1)$ Enqueue and Dequeue time.
3. **Dynamic Singly-Linked List (`AnnouncementList`)**:
   - Stores dynamic university notifications and broadcast banners with $O(1)$ prepend insertion for the latest announcements.
4. **Binary Search Algorithm**:
   - Performs $O(\log N)$ fast lookup on lexicographically sorted university course codes.
5. **Workload Sorting Algorithm**:
   - Computes teaching slot distributions across faculty members and sorts them in descending order to identify unbalanced schedules.

---

## 🔒 Cybersecurity Features

| Security Feature | Implementation Mechanism |
| :--- | :--- |
| **Password Storage** | Salted SHA-256 hashing (64-byte hex digest + unique 16-byte random salt). Plaintext passwords are never stored. |
| **Timing Attack Defense** | Constant-time hash comparison (`diff |= computed[i] ^ expected[i]`). |
| **SQL Injection Defense** | 100% prepared parameterized queries (`sqlite3_prepare_v2`, `sqlite3_bind_*`). |
| **Brute-Force Throttling** | IP and account failure counters lock out authentication attempts after 5 consecutive bad attempts for 15 minutes. |
| **Role-Based Access Control** | Enforced verification on all API routes: `STUDENT` (read-only), `TEACHER` (schedule viewing, cancellation, proxy), `ADMIN` (CRUD, scheduler, user accounts, audit logs). |
| **Session Security** | Pseudo-random 128-bit hexadecimal session tokens with 24-hour expiration TTL. |
| **Audit Logging** | Every administrative and faculty state change is logged with timestamp, user ID, role, action, client IP, and result status into `Audit_Logs`. |

---

## 🗄️ Database Design (SQLite)

The database schema (`timetable.db`) is normalized to 3NF with foreign keys enabled:

- **`Admins`**: Administrative user credentials and contact details.
- **`Teachers`**: Faculty master records, departments, and password hashes.
- **`Students`**: Student accounts linked to specific academic batches.
- **`Batches`**: University sections (`CSE-3A`, `CSE-3B`, `BCA-CYBER`, `IT-3A`).
- **`Subjects`**: Course catalog (`CS501` to `CS512`, Theory vs. Labs).
- **`Classrooms`**: 21 physical venues (12 Classrooms, 6 Labs, 3 Lecture Theatres).
- **`Timetable`**: Core relational grid mapping `(day, slot, batch_id)` uniquely with foreign keys to room, teacher, and subject.
- **`Announcements`**: Broadcast circulars and cancellation alert banners.
- **`Audit_Logs`**: Immutable security audit trail.

---

## 🚀 Quickstart & How to Run

### Prerequisites
- GCC / Clang compiler (`gcc` or `clang`)
- SQLite3 development library (built-in on macOS and standard Linux; `sqlite3`)
- Make utility

### 1. Run Verification Test Suite
Verify all DSA structures, security hashing, database operations, and clash detection:
```bash
make test
```

### 2. Launch the Web Application
```bash
# macOS / Linux
./run_website.sh

# Or directly via Makefile:
make web
```
Then visit **`http://localhost:8080`** in your browser.

### 3. Run the Interactive C Terminal (CLI)
To run the teammate's interactive terminal program:
```bash
make run
```

---

## 👥 Default Evaluation Credentials

| Role | Username | Password | Purpose / Scope |
| :--- | :--- | :--- | :--- |
| **Administrator** | `admin` | `admin123` | Full CRUD on schedules, auto-generation, publish circulars, audit log review. |
| **Faculty Member** | `teacher1` | `teacher123` | View assigned schedule (Ms. Shiwani Bhaskar), report cancellations, assign proxy. |
| **Student** | `student1` | `student123` | View enrolled batch schedule (`CSE-3A`), receive cancellation alerts and proxy notes. |

---

## 📜 Authors & Academic Credits
- **Project Developers:** Student Engineering Team
- **Course / Degree:** Computer Science & Engineering (DSA + Database + Cybersecurity Lab)
- **License:** MIT License
