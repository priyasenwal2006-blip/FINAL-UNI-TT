# 🎓 UniPlan Pro — Backend Engineering Architecture

[![Backend](https://img.shields.io/badge/Backend-Node.js-green.svg)](https://nodejs.org/)
[![Database](https://img.shields.io/badge/Database-Native%20SQLite%20(node%3Asqlite)-blue.svg)](https://nodejs.org/api/sqlite.html)
[![Role](https://img.shields.io/badge/Team%20Role-Backend%20Developer-orange.svg)](#)

This is the dedicated **Backend Layer** for UniPlan Pro, built to convert the static prototype into a **real-time, full-stack university application**.

---

## 🚀 The 3 Features Implemented (As Requested by Faculty)

### 1. Real-Time Student Popup Dialog on Login (`alertService.js`)
- **How it works:** When a professor cancels a class (or assigns a substitute), the backend automatically pushes an urgent broadcast into the `student_alerts` table.
- **Student Experience:** As soon as a student logs into their portal (e.g. `CSE-5A`), an actual **Urgent Popup Modal Box** appears on their screen displaying:
  - Subject code and full title.
  - Day, Period, and Assigned Room.
  - **The Exact Stated Reason** (e.g., *"Faculty Medical Leave"* or *"Emergency Conference"*).
  - An **"I Acknowledge Notice"** button to dismiss it.
- **Persistent Top Tag Banner:** In addition to the popup dialog, a persistent alert banner remains at the top of the schedule so students can continuously reference cancelled sessions.

### 2. Comprehensive Reasons for Availability & Non-Availability (`clashEngine.js`)
- Instead of just returning a boolean `true` or `false`, the backend provides **human-readable justifications**:
  - **Non-Availability Example:**  
    `"Venue Non-Availability: CR-1 is already booked by CS501 (Database Management Systems) conducted by Dr. Rajiv Sharma for batch CSE-5A on Monday 09:00-10:00 AM."`
  - **Availability Example:**  
    `"Venue Availability: CR-12 is completely unreserved and free for booking."`
  - **Available via Cancellation:**  
    `"Venue Availability Note: CR-1 is free because previous session CS501 was CANCELLED by faculty due to: 'Faculty Medical Leave'."`

### 3. Faculty-Wise Timetable Generation Engine (`facultyService.js`)
- Enables department heads and individual instructors to view an **individualized weekly timetable**:
  - Endpoint: `GET /api/faculty/timetable?faculty=Dr.+Rajiv+Sharma`
  - Outputs a complete 6-Day $\times$ 6-Slot schedule filtered strictly for that teacher.
  - Automatically calculates workload metrics:
    - Total weekly teaching hours.
    - Active theory lectures vs lab sessions.
    - Number of cancelled lectures.
    - Number of substitute duties assigned.
    - **Free Office & Research Hours**.

---

## 📁 Backend Directory Structure

```text
backend/
├── server.js            # Main REST API server & HTTP router (Port 5000)
├── database.js          # Native SQLite layer (Vani's Database Layer, timetable.db)
├── clashEngine.js       # Algorithmic conflict resolution & availability reasoning
├── facultyService.js    # Faculty-wise timetable generator & workload calculator
├── alertService.js      # Student popup alert queue & persistent notice tags
├── package.json         # Backend package descriptor & start script
└── README.md            # Technical documentation & viva answers
```

---

## 🛠️ How to Run the Backend

Open Terminal / PowerShell:

```bash
cd "D:\vs program\UNI tt Planner\backend"
node server.js
```

Then open your browser and navigate to:
👉 **`http://localhost:5000`**

---

## 📡 REST API Documentation

| Method | Endpoint | Description |
| :--- | :--- | :--- |
| `GET` | `/api/health` | Health check & SQLite database status |
| `GET` | `/api/schedule` | Get weekly schedule (optional: `?batch=CSE-5A`) |
| `POST` | `/api/schedule` | Add class with clash checking & availability reasons |
| `POST` | `/api/cancel` | Cancel class with reason & broadcast student popup alert |
| `POST` | `/api/substitute` | Assign substitute faculty & broadcast substitute alert |
| `GET` | `/api/student/popup-alerts` | Fetch unread popup alerts for student login |
| `POST` | `/api/student/popup-alerts/dismiss` | Dismiss popup alert once acknowledged |
| `GET` | `/api/student/persistent-tags` | Fetch active alert tags for top schedule banner |
| `GET` | `/api/availability/check` | Check slot with descriptive availability reasons |
| `GET` | `/api/availability/matrix` | Full 21-venue availability matrix for given slot |
| `GET` | `/api/faculty/timetable` | Generate personalized weekly timetable for faculty |
| `GET` | `/api/faculty/workload` | Overview of all 8 teachers' weekly teaching load |
| `GET` | `/api/venues` | Get master list of 21 campus venues (12 CRs, 6 Labs, 3 LTs) |
| `GET` | `/api/faculty` | Get master list of 8 faculty members |
| `POST` | `/api/reset` | Reset database to default official university schedule |

---

## 🎓 Viva Questions & Answers for Backend Developer

### Q1: "What was your specific coding contribution as the Backend Developer?"
> **Answer:**  
> *"Sir/Mam, my core responsibility was engineering the **Server-Side API Architecture and Conflict Engine** in `backend/`:  
> 1. I built the HTTP REST server in `server.js` connecting frontend requests to our SQLite database.  
> 2. I developed `clashEngine.js`, which prevents double-booking across venues, faculty, and batches, and outputs human-readable explanations for why any resource is available or non-available.  
> 3. I implemented `alertService.js`, which pushes real-time urgent broadcast notices to students as a popup modal whenever a faculty cancels a class.  
> 4. I created `facultyService.js`, which dynamically generates personalized weekly timetables and workload statistics for any instructor."*

### Q2: "How does the student popup alert work technically?"
> **Answer:**  
> *"When an instructor cancels a class via `POST /api/cancel`, the backend writes the cancellation reason into our `schedule` table and automatically logs a record into `student_alerts` with `is_dismissed = 0`.  
> When a student logs in with their section, the frontend calls `GET /api/student/popup-alerts?batch=CSE-5A`. If an unread alert exists, our server returns the event payload, which immediately triggers the popup dialog on the student's screen with the exact reason provided by the teacher."*

### Q3: "How does the system explain non-availability of a room or teacher?"
> **Answer:**  
> *"Inside `clashEngine.js`, function `evaluateSlotAvailability()` performs a multi-dimensional constraint check against the database. If a clash occurs, instead of just returning a generic error, it constructs an exact explanation: it identifies the conflicting subject, the active instructor, the assigned batch, and the time slot. If a room is available because a prior session was cancelled, it explicitly notes that the slot was freed due to faculty cancellation."*
