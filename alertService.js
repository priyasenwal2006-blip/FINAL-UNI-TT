// =============================================================================
// UniPlan Backend - Real-Time Student Popup Alert Service (alertService.js)
// Handles popup dialog alerts when students login or refresh their portal
// =============================================================================

const { db } = require('./database');

/**
 * Creates an urgent popup alert when a faculty member cancels a class.
 */
function recordCancellationAlert(session, reason) {
  const insert = db.prepare(`
    INSERT INTO student_alerts (batch, session_id, alert_type, title, message, reason, day, slot, room, faculty, is_dismissed)
    VALUES (?, ?, 'CANCELLATION', ?, ?, ?, ?, ?, ?, ?, 0)
  `);

  const title = `🚨 Urgent Class Cancellation: ${session.subject_code}`;
  const message = `Please note that ${session.subject_name} (${session.subject_code}) on ${session.day} during ${session.slot} in ${session.room} has been CANCELLED.`;

  insert.run(
    session.batch,
    session.id,
    title,
    message,
    reason || 'Faculty Medical Leave / Emergency',
    session.day,
    session.slot,
    session.room,
    session.faculty
  );

  // Also log into audit log
  db.prepare(`
    INSERT INTO audit_logs (action, details)
    VALUES ('CLASS_CANCELLED', ?)
  `).run(`Session ${session.id} (${session.subject_code}) cancelled for batch ${session.batch}. Reason: ${reason}`);
}

/**
 * Creates an urgent popup alert when a substitute faculty is assigned.
 */
function recordSubstituteAlert(session, substituteFaculty, note) {
  const insert = db.prepare(`
    INSERT INTO student_alerts (batch, session_id, alert_type, title, message, reason, day, slot, room, faculty, substitute_faculty, is_dismissed)
    VALUES (?, ?, 'SUBSTITUTE', ?, ?, ?, ?, ?, ?, ?, ?, 0)
  `);

  const title = `🔄 Substitute Faculty Notice: ${session.subject_code}`;
  const message = `Substitute Teacher ${substituteFaculty} will conduct ${session.subject_name} (${session.subject_code}) on ${session.day} during ${session.slot} in ${session.room}.`;

  insert.run(
    session.batch,
    session.id,
    title,
    message,
    note || 'Covering regular curriculum topic',
    session.day,
    session.slot,
    session.room,
    session.faculty,
    substituteFaculty
  );

  db.prepare(`
    INSERT INTO audit_logs (action, details)
    VALUES ('SUBSTITUTE_ASSIGNED', ?)
  `).run(`Substitute ${substituteFaculty} assigned for ${session.subject_code} (${session.batch}) on ${session.day}.`);
}

/**
 * Fetches active popup alerts for students upon logging into their section.
 */
function getActiveStudentAlerts(batch = 'CSE-5A') {
  return db.prepare(`
    SELECT * FROM student_alerts 
    WHERE batch = ? AND is_dismissed = 0
    ORDER BY id DESC
  `).all(batch);
}

/**
 * Returns all active cancellation tags for the persistent top banner.
 */
function getPersistentAlertTags(batch = 'CSE-5A') {
  return db.prepare(`
    SELECT * FROM student_alerts 
    WHERE batch = ?
    ORDER BY id DESC LIMIT 10
  `).all(batch);
}

/**
 * Dismisses a popup alert so it doesn't pop up again for that student.
 */
function dismissStudentAlert(alertId) {
  return db.prepare(`
    UPDATE student_alerts 
    SET is_dismissed = 1 
    WHERE id = ?
  `).run(alertId);
}

module.exports = {
  recordCancellationAlert,
  recordSubstituteAlert,
  getActiveStudentAlerts,
  getPersistentAlertTags,
  dismissStudentAlert
};
