// =============================================================================
// UniPlan Backend - Conflict & Availability Reasoning Engine (clashEngine.js)
// Implements O(1) Constraint Checking & Detailed Human-Readable Explanations
// =============================================================================

const { db } = require('./database');

/**
 * Evaluates whether a requested class slot can be scheduled,
 * and generates detailed reasons for availability OR non-availability.
 */
function evaluateSlotAvailability(day, slot, room, faculty, batch, excludeSessionId = null) {
  const reasons = [];
  const conflicts = [];

  // 1. Check Room Occupancy
  let roomQuery = `
    SELECT * FROM schedule 
    WHERE day = ? AND slot = ? AND room = ? AND is_cancelled = 0
  `;
  const roomParams = [day, slot, room];
  if (excludeSessionId) {
    roomQuery += ' AND id != ?';
    roomParams.push(excludeSessionId);
  }
  const roomOccupant = db.prepare(roomQuery).get(...roomParams);

  if (roomOccupant) {
    conflicts.push({
      type: 'ROOM_CLASH',
      target: room,
      reason: `Venue Non-Availability: ${room} is already booked by ${roomOccupant.subject_code} (${roomOccupant.subject_name}) taken by ${roomOccupant.faculty} for batch ${roomOccupant.batch}.`
    });
  } else {
    // Check if room was freed due to a cancellation
    const cancelledRoom = db.prepare(`
      SELECT * FROM schedule 
      WHERE day = ? AND slot = ? AND room = ? AND is_cancelled = 1
    `).get(day, slot, room);

    if (cancelledRoom) {
      reasons.push(`Venue Availability Note: ${room} is free. A previous session (${cancelledRoom.subject_code}) was cancelled due to: "${cancelledRoom.cancel_reason}".`);
    } else {
      reasons.push(`Venue Availability: ${room} is completely unreserved and free for booking.`);
    }
  }

  // 2. Check Faculty Availability
  let facultyQuery = `
    SELECT * FROM schedule 
    WHERE day = ? AND slot = ? AND (faculty = ? OR substitute_faculty = ?) AND is_cancelled = 0
  `;
  const facultyParams = [day, slot, faculty, faculty];
  if (excludeSessionId) {
    facultyQuery += ' AND id != ?';
    facultyParams.push(excludeSessionId);
  }
  const facultyOccupant = db.prepare(facultyQuery).get(...facultyParams);

  if (facultyOccupant) {
    const isSub = facultyOccupant.substitute_faculty === faculty;
    conflicts.push({
      type: 'FACULTY_CLASH',
      target: faculty,
      reason: `Faculty Non-Availability: ${faculty} is already engaged teaching ${facultyOccupant.subject_code} in venue ${facultyOccupant.room} for batch ${facultyOccupant.batch} ${isSub ? '(as Substitute Faculty)' : ''}.`
    });
  } else {
    reasons.push(`Faculty Availability: ${faculty} has no active teaching obligations during ${slot} on ${day}.`);
  }

  // 3. Check Student Batch Availability
  let batchQuery = `
    SELECT * FROM schedule 
    WHERE day = ? AND slot = ? AND batch = ? AND is_cancelled = 0
  `;
  const batchParams = [day, slot, batch];
  if (excludeSessionId) {
    batchQuery += ' AND id != ?';
    batchParams.push(excludeSessionId);
  }
  const batchOccupant = db.prepare(batchQuery).get(...batchParams);

  if (batchOccupant) {
    conflicts.push({
      type: 'BATCH_CLASH',
      target: batch,
      reason: `Batch Non-Availability: Students of section ${batch} are already attending ${batchOccupant.subject_code} (${batchOccupant.subject_name}) in venue ${batchOccupant.room}.`
    });
  } else {
    reasons.push(`Batch Availability: Students of ${batch} have an open period on ${day} during ${slot}.`);
  }

  const isAvailable = conflicts.length === 0;

  return {
    isAvailable,
    summary: isAvailable
      ? `Slot is 100% AVAILABLE: Room ${room}, Faculty ${faculty}, and Batch ${batch} are all conflict-free.`
      : `Slot is UNAVAILABLE due to ${conflicts.length} conflict(s).`,
    conflicts,
    availabilityReasons: reasons
  };
}

/**
 * Returns full availability matrix for all 21 venues across the week
 * with explicit reasons why each venue is booked or free.
 */
function getVenuesAvailabilityMatrix(day, slot) {
  const venues = db.prepare('SELECT * FROM venues ORDER BY id').all();
  
  return venues.map(venue => {
    const active = db.prepare(`
      SELECT * FROM schedule 
      WHERE day = ? AND slot = ? AND room = ? AND is_cancelled = 0
    `).get(day, slot, venue.id);

    const cancelled = db.prepare(`
      SELECT * FROM schedule 
      WHERE day = ? AND slot = ? AND room = ? AND is_cancelled = 1
    `).get(day, slot, venue.id);

    if (active) {
      return {
        venueId: venue.id,
        venueName: venue.name,
        type: venue.type,
        status: 'OCCUPIED',
        isAvailable: false,
        reason: `Non-Availability: Occupied by ${active.subject_code} (${active.faculty}) for batch ${active.batch}.`,
        session: {
          code: active.subject_code,
          name: active.subject_name,
          faculty: active.faculty,
          batch: active.batch
        }
      };
    } else if (cancelled) {
      return {
        venueId: venue.id,
        venueName: venue.name,
        type: venue.type,
        status: 'FREE_BY_CANCELLATION',
        isAvailable: true,
        reason: `Available: Class ${cancelled.subject_code} was CANCELLED by faculty. Reason: "${cancelled.cancel_reason}".`,
        cancelledSession: cancelled
      };
    } else {
      return {
        venueId: venue.id,
        venueName: venue.name,
        type: venue.type,
        status: 'FREE',
        isAvailable: true,
        reason: `Available: No academic session scheduled. Venue is open for allocation.`
      };
    }
  });
}

module.exports = {
  evaluateSlotAvailability,
  getVenuesAvailabilityMatrix
};
