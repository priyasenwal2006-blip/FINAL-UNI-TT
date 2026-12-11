// =============================================================================
// UniPlan Backend - Faculty-Wise Timetable Generation Engine (facultyService.js)
// Generates personalized weekly schedules, workloads, and free periods for faculty
// =============================================================================

const { db } = require('./database');

const DAYS = ['Monday', 'Tuesday', 'Wednesday', 'Thursday', 'Friday', 'Saturday'];
const SLOTS = [
  '09:00-10:00',
  '10:00-11:00',
  '11:00-12:00',
  '12:00-01:00',
  '02:00-03:00',
  '03:00-04:00'
];

/**
 * Generates an individualized weekly timetable for a given faculty member.
 */
function generateFacultyTimetable(facultyName) {
  if (!facultyName) return null;

  // 1. Fetch all sessions where faculty is primary or substitute
  const sessions = db.prepare(`
    SELECT * FROM schedule 
    WHERE (faculty = ? OR substitute_faculty = ?)
    ORDER BY day, slot
  `).all(facultyName, facultyName);

  // 2. Build 6-Day x 6-Slot Grid
  const grid = {};
  for (const day of DAYS) {
    grid[day] = {};
    for (const slot of SLOTS) {
      grid[day][slot] = {
        isFree: true,
        session: null,
        status: 'FREE_SLOT',
        label: 'Research / Office Hours'
      };
    }
  }

  let totalTeachingHours = 0;
  let activeLectures = 0;
  let labSessions = 0;
  let cancelledSessions = 0;
  let substituteSessions = 0;

  for (const s of sessions) {
    const isPrimary = s.faculty === facultyName;
    const isSubstitute = s.substitute_faculty === facultyName;
    const isCancelled = Boolean(s.is_cancelled);

    let status = 'SCHEDULED';
    let role = 'PRIMARY';

    if (isCancelled && isPrimary) {
      status = 'CANCELLED_BY_YOU';
      cancelledSessions++;
    } else if (isSubstitute) {
      status = 'SUBSTITUTE_DUTY';
      role = 'SUBSTITUTE';
      substituteSessions++;
      totalTeachingHours++;
    } else if (!isCancelled && isPrimary) {
      totalTeachingHours++;
      if (s.type === 'Lab') labSessions++;
      else activeLectures++;
    }

    if (grid[s.day] && grid[s.day][s.slot]) {
      grid[s.day][s.slot] = {
        isFree: false,
        status,
        role,
        session: {
          id: s.id,
          code: s.subject_code,
          name: s.subject_name,
          type: s.type,
          batch: s.batch,
          room: s.room,
          color: s.color,
          isCancelled,
          cancelReason: s.cancel_reason,
          primaryFaculty: s.faculty,
          substituteFaculty: s.substitute_faculty,
          substituteNote: s.substitute_note
        }
      };
    }
  }

  return {
    facultyName,
    summary: {
      totalTeachingHours,
      activeLectures,
      labSessions,
      cancelledSessions,
      substituteSessions,
      freePeriodsPerWeek: (DAYS.length * SLOTS.length) - totalTeachingHours
    },
    days: DAYS,
    slots: SLOTS,
    grid
  };
}

/**
 * Returns a list of all faculty members with high-level workload statistics.
 */
function getAllFacultyWorkload() {
  const allFaculty = db.prepare('SELECT * FROM faculty ORDER BY name').all();
  
  return allFaculty.map(f => {
    const activeCount = db.prepare(`
      SELECT COUNT(*) as count FROM schedule 
      WHERE (faculty = ? AND is_cancelled = 0) OR (substitute_faculty = ?)
    `).get(f.name, f.name).count;

    const cancelledCount = db.prepare(`
      SELECT COUNT(*) as count FROM schedule 
      WHERE faculty = ? AND is_cancelled = 1
    `).get(f.name).count;

    return {
      id: f.id,
      name: f.name,
      department: f.department,
      weeklyHours: activeCount,
      cancelledHours: cancelledCount,
      status: activeCount > 16 ? 'HIGH_LOAD' : 'NORMAL'
    };
  });
}

module.exports = {
  generateFacultyTimetable,
  getAllFacultyWorkload
};
