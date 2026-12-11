
const API_BASE = ''; // Relative path to pure C backend on same host

const STATE = {
  currentDashboard: 'student', // 'student' | 'teacher' | 'admin'
  user: null,                  // { id, username, name, role, batchId }
  token: localStorage.getItem('uniplan_token') || null,
  masters: (typeof window !== 'undefined' && window.DEFAULT_MASTERS) ? window.DEFAULT_MASTERS : {
    subjects: [
      { code: 'TBC301', name: 'Introduction to Data Structures' },
      { code: 'TBC302', name: 'Introduction to Database Management System' },
      { code: 'TBC303', name: 'Digital Logic Design' },
      { code: 'TBC304', name: 'Skills for Career Success - I' },
      { code: 'TBC311', name: 'Foundations of Artificial Intelligence' },
      { code: 'TBC313', name: 'Fundamentals of Cloud Computing' },
      { code: 'PBC301', name: 'Introduction to Data Structures Lab' },
      { code: 'PBC302', name: 'Database Management System Lab' }
    ],
    teachers: [
      { id: 'T01', name: 'Dr. Pramod Mehra' },
      { id: 'T02', name: 'Dr. K. C. Purohit' },
      { id: 'T03', name: 'Dr. Amit Kumar' },
      { id: 'T04', name: 'Dr. D. C. Dobhal' },
      { id: 'T05', name: 'Mr. Yogesh' },
      { id: 'T06', name: 'Mr. J. Bhatt' },
      { id: 'T07', name: 'Dr. Varsha Mittal' },
      { id: 'T08', name: 'Mr. Saurabh Rawat' }
    ],
    rooms: [
      { id: 'CR1', type: 'Classroom 1' },
      { id: 'CR4', type: 'Classroom 4' },
      { id: 'CR5', type: 'Classroom 5' },
      { id: 'CR8', type: 'Classroom 8' },
      { id: 'LT3', type: 'Lecture Theatre 3' },
      { id: 'LT4', type: 'Lecture Theatre 4' },
      { id: 'NCR1', type: 'New Campus Room 1' },
      { id: 'NCR2', type: 'New Campus Room 2' }
    ],
    batches: [
      { id: 'BCA-3-G1', name: 'BCA III Sec G1 (CR1)' },
      { id: 'BCA-3-G2', name: 'BCA III Sec G2 (CR4)' },
      { id: 'BCA-3-G3', name: 'BCA III Sec G3 (CR5)' },
      { id: 'BCA-3-G4', name: 'BCA III Sec G4 (CR1)' },
      { id: 'BCA-3-A1', name: 'BCA III AI/DS Sec A1 (CR1)' },
      { id: 'BCA-3-CYBER', name: 'BCA III Cyber Security' },
      { id: 'MCA-1-G1', name: 'MCA I Sec G1 (LT3)' },
      { id: 'MCA-1-A1', name: 'MCA I Sec A1 AI/DS (LT4)' }
    ]
  },
  studentBatch: 'BCA-3-G1',
  teacherId: 'T01',
  adminBatch: 'BCA-3-G1',
  timetableData: (typeof window !== 'undefined' && window.DEFAULT_TIMETABLE_DATA) ? window.DEFAULT_TIMETABLE_DATA : [],
  availabilityData: null,
  announcements: [],
  // Real-Time Time Simulator & Period Clock
  simulatedTime: {
    enabled: false,
    day: 4, // 0=Mon, 1=Tue, 2=Wed, 3=Thu, 4=Fri, 5=Sat
    slot: 2 // 0=P1 ... 9=P10
  },
  // Class History Log
  classHistory: [],
  // Active Pop-up Alert State
  activePopupAlert: null,
  // Classroom Availability Hub state
  availDay: 4,
  availSlot: 2
};

const DAY_NAMES = ['Mon', 'Tue', 'Wed', 'Thu', 'Fri', 'Sat'];
const PERIOD_TIMES = [
  '08:00 - 08:55 AM',
  '08:55 - 09:50 AM',
  '10:10 - 11:05 AM',
  '11:05 - 12:00 PM',
  '12:00 - 12:55 PM',
  '01:10 - 02:05 PM',
  '02:05 - 03:00 PM',
  '03:10 - 04:05 PM',
  '04:05 - 05:00 PM',
  '05:00 - 05:55 PM'
];

/* -------------------------------------------------------------
 * HTTP / API CLIENT (Safe REST communication with C server)
 * ------------------------------------------------------------- */
async function apiCall(endpoint, method = 'GET', data = null) {
  const headers = { 'Content-Type': 'application/json' };
  if (STATE.token) {
    headers['X-Session-Token'] = STATE.token;
  }

  const options = { method, headers };
  if (data && (method === 'POST' || method === 'PUT' || method === 'DELETE')) {
    options.body = JSON.stringify(data);
  }

  try {
    const res = await fetch(API_BASE + endpoint, options);
    if (!res.ok && res.status === 404) {
      return { ok: false, status: 404 };
    }
    const contentType = res.headers.get('content-type');
    if (contentType && contentType.includes('application/json')) {
      const json = await res.json();
      return { ok: res.ok, status: res.status, data: json };
    }
    const text = await res.text();
    return { ok: res.ok, status: res.status, text };
  } catch (err) {
    return { ok: false, status: 0, error: err.message };
  }
}

/* -------------------------------------------------------------
 * INITIALIZATION
 * ------------------------------------------------------------- */
document.addEventListener('DOMContentLoaded', async () => {
  populateDropdownElements();

  if (STATE.token) {
    const res = await apiCall('/api/auth/me');
    if (res.ok && res.data.authenticated) {
      STATE.user = res.data.user;
      renderUserAuthStatus();
      if (STATE.user.role === 'TEACHER') {
        STATE.teacherId = STATE.user.id;
        switchDashboard('teacher');
      } else if (STATE.user.role === 'ADMIN') {
        switchDashboard('admin');
      } else {
        if (STATE.user.batchId) STATE.studentBatch = STATE.user.batchId;
        switchDashboard('student');
      }
      loadAllData();
      return;
    }
  }

  // Restore custom generated timetable from localStorage if present
  try {
    const savedCustom = localStorage.getItem('uniplan_timetable_custom');
    if (savedCustom) {
      const parsed = JSON.parse(savedCustom);
      if (Array.isArray(parsed) && parsed.length > 0) {
        STATE.timetableData = parsed;
        console.log('[AUTOGEN] Restored custom timetable from localStorage:', parsed.length);
      }
    }
  } catch (e) {}

  updateNavLockIndicators();

  // Landing view: Dedicated Login Page for unauthenticated visitors
  switchDashboard('login', true);
  refreshCaptcha();
  const pInit = document.getElementById('auth-password');
  if (pInit) pInit.value = '';
  await loadAllData();
  initClassHistory();
  checkForUpcomingAlerts(true);

  // Periodic clock check for live class & remaining time (every 15 seconds)
  setInterval(() => {
    if (!STATE.simulatedTime.enabled) {
      renderLiveBannerAndSimulator('student');
      renderLiveBannerAndSimulator('teacher');
      renderLiveBannerAndSimulator('admin');
    }
  }, 15000);
});

function renderUserAuthStatus() {
  const container = document.getElementById('user-pill-container');
  const roleTag = document.getElementById('user-role-tag');
  const nameEl = document.getElementById('user-display-name');
  const btnAuth = document.getElementById('btn-auth-action');

  if (STATE.user) {
    container.style.display = 'flex';
    roleTag.textContent = STATE.user.role;
    nameEl.textContent = STATE.user.name;
    btnAuth.textContent = 'Sign Out';
    btnAuth.onclick = handleLogout;
  } else {
    container.style.display = 'none';
    btnAuth.textContent = 'Sign In';
    btnAuth.onclick = () => switchDashboard('login', true);
  }
}

function formatBatchOptions(selectedId) {
  if (!STATE.masters.batches || STATE.masters.batches.length === 0) return '';

  const groups = {
    '🎓 MCA - Semester I': [],
    '🎓 MCA - Semester III': [],
    '💻 BCA - Semester III & Cyber / BSc': [],
    '💻 BCA - Semester I & BSc': [],
    '🏛️ Other Academic Sections': []
  };

  STATE.masters.batches.forEach(b => {
    if (b.id.startsWith('MCA-1') || b.id.startsWith('MSCIT-1')) {
      groups['🎓 MCA - Semester I'].push(b);
    } else if (b.id.startsWith('MCA-3')) {
      groups['🎓 MCA - Semester III'].push(b);
    } else if (b.id.startsWith('BCA-3') || b.id.startsWith('BSCIT-3') || b.id.startsWith('BSCCS-3')) {
      groups['💻 BCA - Semester III & Cyber / BSc'].push(b);
    } else if (b.id.startsWith('BCA-1') || b.id.startsWith('BSCIT-1') || b.id.startsWith('BSCCS-1')) {
      groups['💻 BCA - Semester I & BSc'].push(b);
    } else {
      groups['🏛️ Other Academic Sections'].push(b);
    }
  });

  let html = '';
  for (const [grpName, list] of Object.entries(groups)) {
    if (list.length > 0) {
      html += `<optgroup label="${grpName}">`;
      list.forEach(b => {
        html += `<option value="${b.id}" ${b.id === selectedId ? 'selected' : ''}>${b.id} — ${b.name}</option>`;
      });
      html += `</optgroup>`;
    }
  }
  return html;
}

function populateDropdownElements() {
  // Populate Student Batch select
  const stuBatchSelect = document.getElementById('student-batch-select');
  if (stuBatchSelect) {
    stuBatchSelect.innerHTML = formatBatchOptions(STATE.studentBatch);
  }

  // Populate Admin Batch filter
  const adminBatchFilter = document.getElementById('admin-batch-filter');
  if (adminBatchFilter) {
    adminBatchFilter.innerHTML = formatBatchOptions(STATE.adminBatch);
  }

  // Populate Teacher dropdown
  const teachSelect = document.getElementById('teacher-faculty-select');
  if (teachSelect) {
    teachSelect.innerHTML = STATE.masters.teachers.map(t =>
      `<option value="${t.id}" ${t.id === STATE.teacherId ? 'selected' : ''}>${t.id}: ${t.name}</option>`
    ).join('');
  }

  // Populate Modal Dropdowns
  const schedBatch = document.getElementById('sched-batch');
  if (schedBatch) {
    schedBatch.innerHTML = formatBatchOptions(STATE.adminBatch);
  }

  const schedSubj = document.getElementById('sched-subject');
  if (schedSubj) {
    schedSubj.innerHTML = STATE.masters.subjects.map(s => `<option value="${s.code}">${s.code} — ${s.name}</option>`).join('');
  }

  const schedTeach = document.getElementById('sched-teacher');
  const subTeach = document.getElementById('sub-teacher');
  if (schedTeach) {
    const opts = STATE.masters.teachers.map(t => `<option value="${t.id}">${t.id}: ${t.name}</option>`).join('');
    schedTeach.innerHTML = opts;
    if (subTeach) subTeach.innerHTML = opts;
  }

  const schedRoom = document.getElementById('sched-room');
  if (schedRoom) {
    schedRoom.innerHTML = STATE.masters.rooms.map(r => `<option value="${r.id}">${r.id} (${r.type})</option>`).join('');
  }
}

/* -------------------------------------------------------------
 * DASHBOARD SWITCHER (STUDENT, TEACHER, ADMIN)
 * ------------------------------------------------------------- */
function switchDashboard(target, bypassCheck = false) {
  // STRICT ACCESS CONTROL:
  // 1) If currently on Student Portal and trying to switch to Teacher/Admin, ALWAYS require fresh login
  //    (even if a Teacher or Admin session was previously active).
  if ((target === 'teacher' || target === 'admin') && !bypassCheck) {
    if (STATE.currentDashboard === 'student') {
      STATE.token = null;
      STATE.user = null;
      localStorage.removeItem('uniplan_token');
      renderUserAuthStatus();
      updateNavLockIndicators();
      showAccessDeniedModal(target, true);
      return false;
    }
  }

  // 2) Stop students & unauthenticated visitors from directly switching to Teacher Dashboard!
  if (target === 'teacher' && !bypassCheck) {
    if (!STATE.user || (STATE.user.role !== 'TEACHER' && STATE.user.role !== 'ADMIN')) {
      showAccessDeniedModal('teacher');
      return false;
    }
  }

  // 3) Stop students & teachers from switching to Admin Dashboard!
  if (target === 'admin' && !bypassCheck) {
    if (!STATE.user || STATE.user.role !== 'ADMIN') {
      showAccessDeniedModal('admin');
      return false;
    }
  }

  STATE.currentDashboard = target;

  // Toggle active header buttons
  document.querySelectorAll('.dash-nav-btn').forEach(btn => btn.classList.remove('active'));
  const activeBtn = document.getElementById(`btn-tab-${target}`);
  if (activeBtn) activeBtn.classList.add('active');

  // Toggle active dashboard panel
  document.querySelectorAll('.dashboard-panel').forEach(p => p.classList.remove('active-panel'));
  const activePanel = document.getElementById(`dashboard-${target}`);
  if (activePanel) activePanel.classList.add('active-panel');

  // Update lock indicators
  updateNavLockIndicators();

  // Build appropriate sidebar for this dashboard
  buildSidebarForRole(target);

  // Render current dashboard data
  if (target !== 'login') {
    refreshActiveDashboardView();
  }
  return true;
}

function buildSidebarForRole(role) {
  const titleEl = document.getElementById('sidebar-role-title');
  const menuEl = document.getElementById('sidebar-menu-list');
  menuEl.innerHTML = '';

  if (role === 'login') {
    titleEl.textContent = 'Portal Access';
    addSidebarItem(menuEl, 'login-auth', '🔐', 'Portal Authentication', true, () => switchDashboard('login', true));
    addSidebarItem(menuEl, 'login-student', '🎓', 'Student Portal', false, () => { selectLoginRole('student'); switchDashboard('login', true); });
    addSidebarItem(menuEl, 'login-teacher', '👨‍🏫', 'Faculty Portal', false, () => { selectLoginRole('teacher'); switchDashboard('login', true); });
    addSidebarItem(menuEl, 'login-admin', '🛡️', 'Administrator Portal', false, () => { selectLoginRole('admin'); switchDashboard('login', true); });
    addSidebarItem(menuEl, 'login-guest', '👥', 'Guest Student View', false, () => continueAsGuestStudent());
  } else if (role === 'student') {
    titleEl.textContent = 'Student Navigation';
    addSidebarItem(menuEl, 'student-timetable', '📅', 'My Timetable', true, () => showStudentSubview('timetable'));
    addSidebarItem(menuEl, 'student-live', '🔴', 'Live Class Status', false, () => { showStudentSubview('timetable'); scrollToLiveSection('student'); });
    addSidebarItem(menuEl, 'student-history', '📜', 'Class History', false, () => showStudentSubview('history'));
    addSidebarItem(menuEl, 'student-avail', '🏫', 'Classroom Availability', false, () => showStudentSubview('availability'));
    addSidebarItem(menuEl, 'student-subjects', '📚', 'Enrolled Subjects', false, () => showStudentSubview('subjects'));
    addSidebarItem(menuEl, 'student-teachers', '👨‍🏫', 'Faculty Directory', false, () => showStudentSubview('teachers'));
    addSidebarItem(menuEl, 'student-rooms', '🏢', '21 Academic Venues', false, () => showStudentSubview('rooms'));
    addSidebarItem(menuEl, 'student-notices', '📢', 'Circulars & Notices', false, () => showStudentSubview('notices'));
  } else if (role === 'teacher') {
    titleEl.textContent = 'Teacher Navigation';
    addSidebarItem(menuEl, 'teacher-schedule', '👨‍🏫', 'My Teaching Routine', true, () => showTeacherSubview('routine'));
    addSidebarItem(menuEl, 'teacher-live', '🔴', 'Live Teaching Session', false, () => { showTeacherSubview('routine'); scrollToLiveSection('teacher'); });
    addSidebarItem(menuEl, 'teacher-history', '📜', 'Teaching History', false, () => showTeacherSubview('history'));
    addSidebarItem(menuEl, 'teacher-avail-hub', '🏫', 'Classroom Availability', false, () => showTeacherSubview('availability'));
    addSidebarItem(menuEl, 'teacher-cancel', '❌', 'Report Cancellation', false, () => openReportCancellationModal());
    addSidebarItem(menuEl, 'teacher-proxy', '🔄', 'Arrange Substitute', false, () => openAssignProxyModal());
    addSidebarItem(menuEl, 'teacher-avail', '📊', 'Matrix View (Bitmask)', false, () => openAvailabilityMatrixModal());
    addSidebarItem(menuEl, 'teacher-circulars', '📢', 'Department Notices', false, () => showStudentSubview('notices'));
  } else if (role === 'admin') {
    titleEl.textContent = 'Admin Navigation';
    addSidebarItem(menuEl, 'admin-timetable', '🛡️', 'Master Schedule Grid', true, () => showAdminSubview('timetable'));
    addSidebarItem(menuEl, 'admin-live', '🔴', 'Live Campus Classes', false, () => { showAdminSubview('timetable'); scrollToLiveSection('admin'); });
    addSidebarItem(menuEl, 'admin-history', '📜', 'University Class History', false, () => showAdminSubview('history'));
    addSidebarItem(menuEl, 'admin-avail-hub', '🏫', 'Classroom Availability Hub', false, () => showAdminSubview('availability'));
    addSidebarItem(menuEl, 'admin-users', '👥', 'Students & Teachers', false, () => showAdminSubview('users'));
    addSidebarItem(menuEl, 'admin-venues', '🏢', 'Venues & Subjects', false, () => showAdminSubview('venues'));
    addSidebarItem(menuEl, 'admin-queue', '📋', 'Pending Changes Desk', false, () => showAdminSubview('queue'));
    addSidebarItem(menuEl, 'admin-audit', '🔒', 'Cybersecurity Audit Logs', false, () => showAdminSubview('audit'));
    addSidebarItem(menuEl, 'admin-export', '📥', 'Export timetable.txt', false, () => exportTimetableFile());
  }
}

function addSidebarItem(parent, id, icon, label, isActive, onClick) {
  const li = document.createElement('li');
  li.className = `sidebar-menu-item ${isActive ? 'active' : ''}`;
  li.id = `sidebar-item-${id}`;
  li.innerHTML = `<span class="icon">${icon}</span><span>${label}</span>`;
  li.onclick = () => {
    parent.querySelectorAll('.sidebar-menu-item').forEach(el => el.classList.remove('active'));
    li.classList.add('active');
    if (onClick) onClick();
  };
  parent.appendChild(li);
}

/* -------------------------------------------------------------
 * DATA LOADING & CACHING
 * ------------------------------------------------------------- */
async function loadAllData() {
  const [ttRes, statsRes, annRes, mRes] = await Promise.all([
    apiCall('/api/timetable'),
    apiCall('/api/stats'),
    apiCall('/api/announcements'),
    apiCall('/api/masters')
  ]);

  if (mRes.ok && mRes.data.subjects) {
    STATE.masters = mRes.data;
    populateDropdownElements();
  }

  if (ttRes.ok) {
    if (Array.isArray(ttRes.data)) {
      STATE.timetableData = ttRes.data;
    } else if (ttRes.data && Array.isArray(ttRes.data.data)) {
      STATE.timetableData = ttRes.data.data;
    }
  }

  if (annRes.ok && Array.isArray(annRes.data)) {
    STATE.announcements = annRes.data;
  }

  refreshActiveDashboardView();
  updateGlobalStats(statsRes.ok ? statsRes.data : null);
}

function refreshActiveDashboardView() {
  renderStudentDashboard();
  renderTeacherDashboard();
  renderAdminDashboard();
  renderLiveBannerAndSimulator('student');
  renderLiveBannerAndSimulator('teacher');
  renderLiveBannerAndSimulator('admin');
  renderNotificationsList();
}

/* -------------------------------------------------------------
 * 1. STUDENT DASHBOARD RENDERER
 * ------------------------------------------------------------- */
function onStudentBatchChange() {
  STATE.studentBatch = document.getElementById('student-batch-select').value;
  renderStudentDashboard();
}

function renderStudentDashboard() {
  const heading = document.getElementById('student-grid-heading');
  if (heading) heading.textContent = `Section ${STATE.studentBatch} — Weekly Timetable Schedule`;

  // Render Live Student Alerts (Cancellations & Substitutes)
  const alertContainer = document.getElementById('student-alerts-container');
  if (alertContainer) {
    alertContainer.innerHTML = '';

    const batchSlots = STATE.timetableData.filter(x => x.batchId === STATE.studentBatch);
    const cancelled = batchSlots.filter(x => x.isCancelled);
    const substituted = batchSlots.filter(x => x.substituteTeacherId && !x.isCancelled);

    if (cancelled.length === 0 && substituted.length === 0 && STATE.announcements.length === 0) {
      alertContainer.innerHTML = `
        <div class="notice-box notice-info">
          <span class="notice-icon">ℹ️</span>
          <div class="notice-body">
            <h4>All lectures are running on standard schedule</h4>
            <p>No class cancellations or substitute instructor arrangements reported for section ${STATE.studentBatch}.</p>
          </div>
        </div>
      `;
    }

    cancelled.forEach(slot => {
      const box = document.createElement('div');
      box.className = 'notice-box notice-cancellation';
      box.innerHTML = `
        <span class="notice-icon">❌</span>
        <div class="notice-body">
          <h4>[CLASS CANCELLED] ${slot.subjectCode} (${slot.subjectName}) on ${DAY_NAMES[slot.day]} Period ${slot.slot + 1}</h4>
          <p>Reason: <strong>${escapeHtml(slot.cancelReason || 'Faculty Medical Leave')}</strong> — Room: ${slot.roomId}</p>
        </div>
      `;
      alertContainer.appendChild(box);
    });

    substituted.forEach(slot => {
      const box = document.createElement('div');
      box.className = 'notice-box notice-substitute';
      box.innerHTML = `
        <span class="notice-icon">🔄</span>
        <div class="notice-body">
          <h4>[SUBSTITUTE TEACHER] ${slot.subjectCode} on ${DAY_NAMES[slot.day]} Period ${slot.slot + 1}</h4>
          <p>Instructor: <strong>${escapeHtml(slot.substituteTeacherName || slot.substituteTeacherId)}</strong> (covering for ${slot.teacherName}) • Topic: <em>${escapeHtml(slot.substituteNote || 'Standard curriculum')}</em></p>
        </div>
      `;
      alertContainer.appendChild(box);
    });
  }

  // Student KPIs
  const batchClasses = STATE.timetableData.filter(x => x.batchId === STATE.studentBatch);
  const total = batchClasses.length;
  const cancCount = batchClasses.filter(x => x.isCancelled).length;
  const subCount = batchClasses.filter(x => x.substituteTeacherId && !x.isCancelled).length;
  const activeCount = total - cancCount;

  setElText('kpi-student-total', total);
  setElText('kpi-student-active', activeCount);
  setElText('kpi-student-cancelled', cancCount);
  setElText('kpi-student-substitute', subCount);

  // Render Student Grid
  renderGridIntoTable('student-grid-body', batchClasses, false);
}

function showStudentSubview(viewType) {
  const tableView = document.getElementById('student-table-view');
  const dirView = document.getElementById('student-directory-view');
  const historyView = document.getElementById('student-history-view');
  const availView = document.getElementById('student-availability-view');
  const dirTitle = document.getElementById('student-dir-title');
  const dirContent = document.getElementById('student-dir-content');

  if (tableView) tableView.style.display = 'none';
  if (dirView) dirView.style.display = 'none';
  if (historyView) historyView.style.display = 'none';
  if (availView) availView.style.display = 'none';

  if (viewType === 'timetable') {
    if (tableView) tableView.style.display = 'block';
  } else if (viewType === 'history') {
    if (historyView) {
      historyView.style.display = 'block';
      renderClassHistoryView('student-history-content', STATE.studentBatch);
    }
  } else if (viewType === 'availability') {
    if (availView) {
      availView.style.display = 'block';
      renderClassroomAvailabilityHub('student-availability-content');
    }
  } else {
    if (dirView) {
      dirView.style.display = 'block';

    if (viewType === 'subjects') {
      dirTitle.textContent = 'Enrolled Subjects Directory';
      dirContent.innerHTML = `
        <div style="display: grid; grid-template-columns: repeat(auto-fill, minmax(260px, 1fr)); gap: 14px;">
          ${STATE.masters.subjects.map(s => `
            <div style="border: 1px solid var(--border-color); border-radius: 4px; padding: 14px; background: #FFF; border-left: 3px solid var(--slate-navy);">
              <div style="font-weight: 800; font-size: 14px; color: var(--slate-navy);">${s.code}</div>
              <div style="font-size: 12.5px; font-weight: 600; margin-top: 3px;">${s.name}</div>
              <div style="font-size: 11px; color: var(--text-muted); margin-top: 4px;">Department of Computer Science • 4 Credits</div>
            </div>
          `).join('')}
        </div>
      `;
    } else if (viewType === 'teachers') {
      dirTitle.textContent = 'Faculty Member Directory';
      dirContent.innerHTML = `
        <div style="display: grid; grid-template-columns: repeat(auto-fill, minmax(260px, 1fr)); gap: 14px;">
          ${STATE.masters.teachers.map(t => `
            <div style="border: 1px solid var(--border-color); border-radius: 4px; padding: 14px; background: #FFF; border-left: 3px solid var(--muted-gold);">
              <div style="font-weight: 800; font-size: 14px; color: var(--slate-navy);">${t.id}</div>
              <div style="font-size: 12.5px; font-weight: 600; margin-top: 3px;">${t.name}</div>
              <div style="font-size: 11px; color: var(--text-muted); margin-top: 4px;">Assistant Professor • Computer Science & Engineering</div>
            </div>
          `).join('')}
        </div>
      `;
    } else if (viewType === 'rooms') {
      dirTitle.textContent = 'University Venues Directory (21 Total)';
      dirContent.innerHTML = `
        <div style="display: grid; grid-template-columns: repeat(auto-fill, minmax(220px, 1fr)); gap: 12px;">
          ${STATE.masters.rooms.map(r => `
            <div style="border: 1px solid var(--border-color); border-radius: 4px; padding: 12px; background: #FFF; border-left: 3px solid var(--slate-navy);">
              <div style="font-weight: 700; color: var(--slate-navy);">${r.id}</div>
              <div style="font-size: 11.5px; color: var(--text-dark); margin-top: 2px;">${r.type}</div>
              <div style="font-size: 10px; color: var(--text-muted); margin-top: 3px;">Capacity: 60 • Clash Checked</div>
            </div>
          `).join('')}
        </div>
      `;
    } else if (viewType === 'notices') {
      dirTitle.textContent = 'Official Academic Circulars & Notices';
      if (STATE.announcements.length === 0) {
        dirContent.innerHTML = '<p style="color: var(--text-muted);">No circulars broadcasted at this moment.</p>';
      } else {
        dirContent.innerHTML = STATE.announcements.map(ann => `
          <div style="border: 1px solid var(--border-color); border-radius: 4px; padding: 14px; background: #FFF; margin-bottom: 12px;">
            <div style="display: flex; justify-content: space-between; align-items: center; margin-bottom: 4px;">
              <h4 style="font-size: 14px; font-weight: 700; color: var(--slate-navy);">${escapeHtml(ann.title)}</h4>
              <span style="font-size: 11px; color: var(--text-muted);">${ann.createdAt}</span>
            </div>
            <p style="font-size: 12.5px; color: #334155;">${escapeHtml(ann.content)}</p>
            <div style="font-size: 11px; color: var(--text-muted); margin-top: 6px; border-top: 1px dashed var(--border-color); padding-top: 4px;">
              Issued by: <strong>${escapeHtml(ann.authorName)} (${ann.authorRole})</strong> • Target: <strong>${ann.targetRole}</strong>
            </div>
          </div>
        `).join('');
      }
    }
  }
}
}

/* -------------------------------------------------------------
 * 2. TEACHER DASHBOARD RENDERER
 * ------------------------------------------------------------- */
function onTeacherSelectChange() {
  STATE.teacherId = document.getElementById('teacher-faculty-select').value;
  renderTeacherDashboard();
}

function renderTeacherDashboard() {
  const teacherObj = STATE.masters.teachers.find(t => t.id === STATE.teacherId);
  const heading = document.getElementById('teacher-grid-heading');
  if (heading && teacherObj) {
    heading.textContent = `Assigned Teaching Schedule — ${teacherObj.id}: ${teacherObj.name}`;
  }

  // Filter teacher's assigned classes or proxy classes
  const teacherClasses = STATE.timetableData.filter(x => x.teacherId === STATE.teacherId || x.substituteTeacherId === STATE.teacherId);

  // Teacher KPIs
  const loadCount = teacherClasses.filter(x => x.teacherId === STATE.teacherId).length;
  const leavesCount = teacherClasses.filter(x => x.teacherId === STATE.teacherId && x.isCancelled).length;
  const proxyCount = teacherClasses.filter(x => x.substituteTeacherId === STATE.teacherId).length;
  const todayDay = (new Date().getDay() + 6) % 7; // Convert Sun-Sat to Mon(0)-Sat(5)
  const todayClasses = teacherClasses.filter(x => x.day === todayDay && !x.isCancelled);

  setElText('kpi-teacher-load', loadCount);
  setElText('kpi-teacher-today', todayClasses.length);
  setElText('kpi-teacher-leaves', leavesCount);
  setElText('kpi-teacher-proxy', proxyCount);

  // Render Teacher's Grid
  renderGridIntoTable('teacher-grid-body', teacherClasses, true);

  // Render Substitute Arrangements Table
  const subContainer = document.getElementById('teacher-sub-list-body');
  if (subContainer) {
    const substituted = STATE.timetableData.filter(x => x.substituteTeacherId);
    if (substituted.length === 0) {
      subContainer.innerHTML = '<p style="color: var(--text-muted); font-size: 12px;">No active substitute teacher arrangements recorded.</p>';
    } else {
      subContainer.innerHTML = `
        <table class="avail-table">
          <thead>
            <tr>
              <th>Day & Slot</th>
              <th>Section</th>
              <th>Subject</th>
              <th>Regular Faculty</th>
              <th>Substitute Proxy</th>
              <th>Instructional Note</th>
              <th>Status</th>
            </tr>
          </thead>
          <tbody>
            ${substituted.map(s => `
              <tr>
                <td><strong>${DAY_NAMES[s.day]} Period ${s.slot + 1}</strong> (${PERIOD_TIMES[s.slot]})</td>
                <td><span class="role-tag" style="background:#E2E8F0; color:#1E293B;">${s.batchId}</span></td>
                <td><strong>${s.subjectCode}</strong>: ${escapeHtml(s.subjectName)}</td>
                <td>${s.teacherName}</td>
                <td><strong style="color: var(--warning-amber);">🔄 ${s.substituteTeacherName || s.substituteTeacherId}</strong></td>
                <td><em>${escapeHtml(s.substituteNote || 'Lecture coverage')}</em></td>
                <td><span class="avail-tag-free" style="background: var(--muted-gold-soft); color: var(--warning-amber);">Proxy Assigned</span></td>
              </tr>
            `).join('')}
          </tbody>
        </table>
      `;
    }
  }
}

function showTeacherSubview(subview) {
  const tableCard = document.querySelector('#dashboard-teacher .table-card:nth-of-type(1)');
  const subRoutineCard = document.getElementById('teacher-routine-sub-card');
  const subviewCard = document.getElementById('teacher-subview-card');
  const subviewTitle = document.getElementById('teacher-subview-title');
  const subviewSubtitle = document.getElementById('teacher-subview-subtitle');

  if (subview === 'routine') {
    if (tableCard) tableCard.style.display = 'block';
    if (subRoutineCard) subRoutineCard.style.display = 'block';
    if (subviewCard) subviewCard.style.display = 'none';
    renderTeacherDashboard();
  } else if (subview === 'history') {
    if (tableCard) tableCard.style.display = 'none';
    if (subRoutineCard) subRoutineCard.style.display = 'none';
    if (subviewCard) {
      subviewCard.style.display = 'block';
      if (subviewTitle) subviewTitle.textContent = `Teaching Session History — Faculty ${STATE.teacherId}`;
      if (subviewSubtitle) subviewSubtitle.textContent = 'Historical log of conducted, cancelled and proxy sessions';
      renderClassHistoryView('teacher-subview-content', null, STATE.teacherId);
    }
  } else if (subview === 'availability') {
    if (tableCard) tableCard.style.display = 'none';
    if (subRoutineCard) subRoutineCard.style.display = 'none';
    if (subviewCard) {
      subviewCard.style.display = 'block';
      if (subviewTitle) subviewTitle.textContent = 'Campus Classroom Availability Hub (21 Academic Venues)';
      if (subviewSubtitle) subviewSubtitle.textContent = 'Check real-time venue availability and room routines';
      renderClassroomAvailabilityHub('teacher-subview-content');
    }
  }
}

/* -------------------------------------------------------------
 * 3. ADMIN DASHBOARD RENDERER
 * ------------------------------------------------------------- */
function onAdminFilterChange() {
  STATE.adminBatch = document.getElementById('admin-batch-filter').value;
  renderAdminDashboard();
}

function renderAdminDashboard() {
  const heading = document.getElementById('admin-grid-heading');
  if (heading) {
    heading.textContent = `Master Academic Curriculum Grid — Section ${STATE.adminBatch}`;
  }

  const batchClasses = STATE.timetableData.filter(x => x.batchId === STATE.adminBatch);
  renderGridIntoTable('admin-grid-body', batchClasses, true, true);
}

function showAdminSubview(subview) {
  const masterGridCard = document.getElementById('admin-master-grid-card');
  const subviewCard = document.getElementById('admin-subview-card');
  const titleEl = document.getElementById('admin-subview-title');
  const contentEl = document.getElementById('admin-subview-content');

  if (subview === 'timetable') {
    masterGridCard.style.display = 'block';
    subviewCard.style.display = 'none';
  } else {
    masterGridCard.style.display = 'none';
    subviewCard.style.display = 'block';

    if (subview === 'users') {
      titleEl.textContent = 'Enrolled Students & Faculty Members';
      contentEl.innerHTML = `
        <div style="display: grid; grid-template-columns: 1fr 1fr; gap: 20px;">
          <div>
            <h4 style="margin-bottom: 10px; color: var(--slate-navy); font-weight: 700;">Faculty Members (8 Total)</h4>
            <table class="avail-table">
              <thead><tr><th>ID</th><th>Faculty Name</th><th>Username</th></tr></thead>
              <tbody>
                ${STATE.masters.teachers.map((t, i) => `<tr><td><strong>${t.id}</strong></td><td>${t.name}</td><td><code>teacher${i+1}</code></td></tr>`).join('')}
              </tbody>
            </table>
          </div>
          <div>
            <h4 style="margin-bottom: 10px; color: var(--slate-navy); font-weight: 700;">Enrolled Student Demo Accounts</h4>
            <table class="avail-table">
              <thead><tr><th>Roll ID</th><th>Name</th><th>Section</th><th>Login</th></tr></thead>
              <tbody>
                <tr><td>STU101</td><td>Aarav Sharma</td><td>CSE-3A</td><td><code>student1</code></td></tr>
                <tr><td>STU102</td><td>Diya Patel</td><td>CSE-3A</td><td><code>student2</code></td></tr>
                <tr><td>STU201</td><td>Rohan Verma</td><td>CSE-3B</td><td><code>student3</code></td></tr>
                <tr><td>CYBER01</td><td>Priya Singh</td><td>BCA-CYBER</td><td><code>student4</code></td></tr>
              </tbody>
            </table>
          </div>
        </div>
      `;
    } else if (subview === 'venues') {
      titleEl.textContent = 'Venues (21 Total) & Curriculum Master';
      contentEl.innerHTML = `
        <div style="display: grid; grid-template-columns: repeat(auto-fill, minmax(220px, 1fr)); gap: 12px;">
          ${STATE.masters.rooms.map(r => `
            <div style="border: 1px solid var(--border-color); border-radius: 4px; padding: 12px; background: #FFF; border-left: 3px solid var(--slate-navy);">
              <div style="font-weight: 700; color: var(--slate-navy);">${r.id}</div>
              <div style="font-size: 11.5px;">${r.type}</div>
              <div style="font-size: 10px; color: var(--text-muted); margin-top: 4px;">Status: Available for Classes</div>
            </div>
          `).join('')}
        </div>
      `;
    } else if (subview === 'queue') {
      titleEl.textContent = 'Pending Schedule Changes & Class Actions Desk';
      const cancelledOrSub = STATE.timetableData.filter(x => x.isCancelled || x.substituteTeacherId);
      if (cancelledOrSub.length === 0) {
        contentEl.innerHTML = '<p style="color: var(--text-muted);">No modified or cancelled classes found in active database.</p>';
      } else {
        contentEl.innerHTML = `
          <table class="avail-table">
            <thead>
              <tr><th>Slot</th><th>Section</th><th>Subject</th><th>Faculty</th><th>Condition</th><th>Details</th><th>Action</th></tr>
            </thead>
            <tbody>
              ${cancelledOrSub.map(s => `
                <tr>
                  <td><strong>${DAY_NAMES[s.day]} P${s.slot+1}</strong></td>
                  <td>${s.batchId}</td>
                  <td>${s.subjectCode}</td>
                  <td>${s.teacherName}</td>
                  <td>${s.isCancelled ? '<span class="avail-tag-booked">Cancelled</span>' : '<span class="avail-tag-free" style="background:var(--muted-gold-soft);color:var(--warning-amber);">Proxy</span>'}</td>
                  <td>${escapeHtml(s.cancelReason || s.substituteNote || '--')}</td>
                  <td><button class="btn-slot-tiny" onclick="handleRestoreSlot({day:${s.day},slot:${s.slot},batchId:'${s.batchId}',subjectCode:'${s.subjectCode}'})">Restore Regular</button></td>
                </tr>
              `).join('')}
            </tbody>
          </table>
        `;
      }
    } else if (subview === 'history') {
      titleEl.textContent = 'Master University Class History & Conducted Lectures';
      renderClassHistoryView('admin-subview-content');
    } else if (subview === 'availability') {
      titleEl.textContent = 'Campus Classroom Availability Hub (21 Academic Venues)';
      renderClassroomAvailabilityHub('admin-subview-content');
    } else if (subview === 'audit') {
      titleEl.textContent = 'Cybersecurity Audit Logs (Immutable Event Trail)';
      contentEl.innerHTML = '<p style="color: var(--text-muted);">Fetching cryptographic security trail from SQLite...</p>';
      loadAuditLogsTable(contentEl);
    }
  }
}

async function loadAuditLogsTable(container) {
  const res = await apiCall('/api/audit-logs');
  if (res.ok && res.data.length > 0) {
    container.innerHTML = `
      <table class="avail-table">
        <thead>
          <tr><th>Timestamp</th><th>User ID</th><th>Role</th><th>Action</th><th>Details</th><th>IP</th><th>Status</th></tr>
        </thead>
        <tbody>
          ${res.data.map(log => `
            <tr>
              <td style="font-family: monospace; font-size: 11px;">${log.timestamp}</td>
              <td><strong>${escapeHtml(log.userId)}</strong></td>
              <td><span class="role-tag" style="background:#E2E8F0; color:#1E293B;">${log.role}</span></td>
              <td><code>${escapeHtml(log.action)}</code></td>
              <td>${escapeHtml(log.details)}</td>
              <td style="font-family: monospace; font-size: 11px;">${log.ip}</td>
              <td><span class="avail-tag-free" style="background:${log.status === 'SUCCESS' ? '#DCFCE7' : '#FFE4E6'}; color:${log.status === 'SUCCESS' ? '#15803D' : '#BE123C'};">${log.status}</span></td>
            </tr>
          `).join('')}
        </tbody>
      </table>
    `;
  } else {
    container.innerHTML = '<p style="color: var(--text-muted);">No audit records found.</p>';
  }
}

/* -------------------------------------------------------------
 * 4. UNIVERSAL GRID RENDERER
 * ------------------------------------------------------------- */
function renderGridIntoTable(tbodyId, classList, allowTeacherActions = false, allowAdminDelete = false) {
  const tbody = document.getElementById(tbodyId);
  if (!tbody) return;
  tbody.innerHTML = '';

  const live = getLiveClassState();

  for (let s = 0; s < PERIOD_TIMES.length; s++) {
    const tr = document.createElement('tr');

    // Slot Label column
    const timeTd = document.createElement('td');
    timeTd.className = 'time-slot-label';
    const isLiveSlot = (live.slotIndex === s);
    const liveTag = isLiveSlot ? '<span class="tag-live-slot-indicator">LIVE</span>' : '';
    timeTd.innerHTML = `<strong>P${s + 1}</strong>${liveTag}<span>${PERIOD_TIMES[s]}</span>`;
    tr.appendChild(timeTd);

    // Days Mon-Sat
    for (let d = 0; d < 6; d++) {
      const td = document.createElement('td');
      const item = classList.find(x => x.day === d && x.slot === s);
      const isLiveCell = (d === live.dayIndex && s === live.slotIndex);

      if (item) {
        td.appendChild(createCellElement(item, allowTeacherActions, allowAdminDelete, isLiveCell));
      } else {
        const freeDiv = document.createElement('div');
        freeDiv.className = 'free-period-cell';
        if (isLiveCell) {
          freeDiv.innerHTML = '<span style="color:#BE123C; font-weight:700;">🔴 Recess / Free</span>';
          freeDiv.style.border = '1.5px dashed #BE123C';
          freeDiv.style.background = '#FFF1F2';
        } else {
          freeDiv.textContent = 'Free Period';
        }
        if (allowAdminDelete) {
          freeDiv.style.cursor = 'pointer';
          freeDiv.title = 'Click to schedule class in this slot';
          freeDiv.onclick = () => {
            document.getElementById('sched-day').value = d;
            document.getElementById('sched-slot').value = s;
            document.getElementById('sched-batch').value = STATE.adminBatch;
            openScheduleModal();
          };
        }
        td.appendChild(freeDiv);
      }
      tr.appendChild(td);
    }
    tbody.appendChild(tr);
  }
}

function createCellElement(slot, allowTeacherActions, allowAdminDelete, isLive = false) {
  const div = document.createElement('div');
  const liveClass = (isLive && !slot.isCancelled) ? 'is-live-class-cell' : '';
  div.className = `timetable-slot-cell ${slot.isCancelled ? 'is-cancelled' : ''} ${slot.substituteTeacherId && !slot.isCancelled ? 'is-substitute' : ''} ${liveClass}`;

  let statusFlag = '';
  if (slot.isCancelled) {
    statusFlag = `<span class="badge-flag-cancelled">Cancelled</span>`;
  } else if (slot.substituteTeacherId) {
    statusFlag = `<span class="badge-flag-substitute">Proxy</span>`;
  }

  const liveBadge = (isLive && !slot.isCancelled)
    ? `<span class="badge-live-pulse-cell"><span style="width:5px; height:5px; background:#FFF; border-radius:50%; display:inline-block;"></span>LIVE NOW</span>`
    : '';

  let teacherLine = `👨‍🏫 ${slot.teacherName}`;
  if (slot.substituteTeacherId && !slot.isCancelled) {
    teacherLine = `🔄 <strong>Proxy:</strong> ${slot.substituteTeacherName || slot.substituteTeacherId}`;
  }

  let reasonNotice = '';
  if (slot.isCancelled) {
    reasonNotice = `<div class="cell-reason-alert">❌ Reason: ${escapeHtml(slot.cancelReason || 'Faculty Medical Leave')}</div>`;
  } else if (slot.substituteTeacherId && slot.substituteNote) {
    reasonNotice = `<div class="cell-reason-alert sub-alert">📌 ${escapeHtml(slot.substituteNote)}</div>`;
  }

  div.innerHTML = `
    <div class="cell-subject-row">
      <span>${slot.subjectCode} ${statusFlag} ${liveBadge}</span>
      <span class="venue-tag">${slot.roomId}</span>
    </div>
    <div class="cell-subject-title" title="${escapeHtml(slot.subjectName)}">${escapeHtml(slot.subjectName)}</div>
    <div class="cell-teacher-name">${teacherLine}</div>
    ${reasonNotice}
  `;

  // Action Buttons
  if (allowTeacherActions || allowAdminDelete) {
    const actions = document.createElement('div');
    actions.className = 'slot-action-toolbar';

    if (!slot.isCancelled) {
      const btnCancel = document.createElement('button');
      btnCancel.className = 'btn-slot-tiny danger-hover';
      btnCancel.textContent = 'Cancel';
      btnCancel.onclick = () => openCancelModalWithSlot(slot);
      actions.appendChild(btnCancel);
    }

    if (!slot.isCancelled && !slot.substituteTeacherId) {
      const btnProxy = document.createElement('button');
      btnProxy.className = 'btn-slot-tiny';
      btnProxy.textContent = 'Proxy';
      btnProxy.onclick = () => openProxyModalWithSlot(slot);
      actions.appendChild(btnProxy);
    }

    if (slot.isCancelled || slot.substituteTeacherId) {
      const btnRest = document.createElement('button');
      btnRest.className = 'btn-slot-tiny';
      btnRest.textContent = 'Restore';
      btnRest.onclick = () => handleRestoreSlot(slot);
      actions.appendChild(btnRest);
    }

    if (allowAdminDelete) {
      const btnDel = document.createElement('button');
      btnDel.className = 'btn-slot-tiny danger-hover';
      btnDel.textContent = '✕';
      btnDel.title = 'Remove Slot Booking';
      btnDel.onclick = () => handleDeleteSlot(slot);
      actions.appendChild(btnDel);
    }

    div.appendChild(actions);
  }

  return div;
}

function updateGlobalStats(stats) {
  if (stats) {
    setElText('kpi-admin-total', stats.totalClasses);
    setElText('kpi-admin-cancelled', stats.cancelledClasses);
    setElText('kpi-admin-substitute', stats.substituteClasses);
  }
}

/* -------------------------------------------------------------
 * 5. MODALS & SUBMISSIONS
 * ------------------------------------------------------------- */
function openModal(id) {
  const el = document.getElementById(id);
  if (el) el.classList.remove('hidden');
}

function closeModal(id) {
  const el = document.getElementById(id);
  if (el) el.classList.add('hidden');
}

function toggleAuthModal() {
  refreshCaptcha();
  const pEl = document.getElementById('auth-password');
  if (pEl) pEl.value = '';
  switchDashboard('login', true);
}

let currentLoginRole = 'student';

function selectLoginRole(role) {
  currentLoginRole = role;
  document.querySelectorAll('.role-tab-btn').forEach(b => b.classList.remove('active'));
  const btn = document.getElementById(`btn-role-${role}`);
  if (btn) btn.classList.add('active');

  const uInput = document.getElementById('auth-username');
  const pInput = document.getElementById('auth-password');
  const hintEl = document.getElementById('role-hint-text');
  const errBox = document.getElementById('auth-error-box');

  if (errBox) errBox.style.display = 'none';
  if (pInput) pInput.value = '';

  if (role === 'student') {
    if (uInput) { uInput.placeholder = 'Student Roll No. / ID (e.g. 2512370023)'; uInput.value = 'student1'; }
    if (hintEl) hintEl.textContent = 'Student Timetable Portal — View Section Schedule';
  } else if (role === 'teacher') {
    if (uInput) { uInput.placeholder = 'Faculty Employee ID (e.g. EMP-T01)'; uInput.value = 'teacher1'; }
    if (hintEl) hintEl.textContent = 'Faculty Portal — Mark Attendance & Arrange Proxy';
  } else if (role === 'admin') {
    if (uInput) { uInput.placeholder = 'Administrator Username (e.g. admin)'; uInput.value = 'admin'; }
    if (hintEl) hintEl.textContent = 'Academic Administration — Master Timetable Grid';
  }

  refreshCaptcha();
}

function togglePasswordVisibility() {
  const pInput = document.getElementById('auth-password');
  if (pInput) {
    pInput.type = (pInput.type === 'password') ? 'text' : 'password';
  }
}

const CAPTCHAS = ['RRPU14', '7B9K2M', 'GEU88X', 'T4M9Q1', 'W2P8NV', '9K4J7R'];
function refreshCaptcha() {
  const disp = document.getElementById('captcha-display');
  const inp = document.getElementById('auth-captcha');
  const current = disp ? disp.textContent.trim() : '';
  const pool = CAPTCHAS.filter(c => c !== current);
  const next = pool[Math.floor(Math.random() * pool.length)] || CAPTCHAS[0];
  if (disp) disp.textContent = next;
  if (inp) inp.value = '';
}

function quickFill(uname, pword) {
  const uInput = document.getElementById('auth-username');
  const pInput = document.getElementById('auth-password');
  if (uInput) uInput.value = uname;
  if (pInput) pInput.value = pword;
}

async function handleAuthSubmit(e) {
  e.preventDefault();
  const uname = document.getElementById('auth-username').value.trim();
  const pword = document.getElementById('auth-password').value;
  const captchaEl = document.getElementById('auth-captcha');
  const captchaDisp = document.getElementById('captcha-display');
  const enteredCaptcha = (captchaEl ? captchaEl.value : '').trim();
  const expectedCaptcha = (captchaDisp ? captchaDisp.textContent : '').trim();
  const errBox = document.getElementById('auth-error-box');
  if (errBox) errBox.style.display = 'none';

  // Require manual password entry
  if (!uname || !pword) {
    if (errBox) {
      errBox.textContent = 'Please enter both your ID/Username and Password.';
      errBox.style.display = 'block';
    }
    return;
  }

  // Strictly validate Captcha (no autofill)
  if (!enteredCaptcha || enteredCaptcha.toUpperCase() !== expectedCaptcha.toUpperCase()) {
    if (errBox) {
      errBox.textContent = 'Invalid or missing Captcha. Please type the exact code shown above.';
      errBox.style.display = 'block';
    }
    refreshCaptcha();
    if (captchaEl) captchaEl.focus();
    return;
  }

  let loginSuccess = false;
  let serverErrorMsg = 'Invalid credentials. Please verify your ID and password.';
  try {
    const res = await apiCall('/api/auth/login', 'POST', { username: uname, password: pword, role: currentLoginRole });
    if (res.ok && res.data && res.data.success) {
      STATE.token = res.data.token;
      STATE.user = res.data.user;
      localStorage.setItem('uniplan_token', STATE.token);
      loginSuccess = true;
    } else if (res.data && res.data.error) {
      serverErrorMsg = res.data.error;
    }
  } catch (err) {
    // API server not responding, fallback to client-side authentication
  }

  // Fallback verification if API is offline, static, or uses legacy DB hashes
  if (!loginSuccess) {
    const lower = uname.toLowerCase();
    if ((lower === 'admin' || lower.startsWith('adm') || (currentLoginRole === 'admin' && !lower.startsWith('stu') && !lower.startsWith('teach'))) && pword === 'admin123') {
      STATE.user = { id: 'ADM001', username: uname, name: 'Academic Registrar', role: 'ADMIN' };
      STATE.adminBatch = 'BCA-3-G1';
      loginSuccess = true;
    } else if ((lower.startsWith('teach') || lower.startsWith('emp') || (currentLoginRole === 'teacher' && !lower.startsWith('stu') && !lower.startsWith('adm'))) && pword === 'teacher123') {
      STATE.user = { id: 'T01', username: uname, name: 'Dr. Pramod Mehra', role: 'TEACHER' };
      STATE.teacherId = 'T01';
      loginSuccess = true;
    } else if ((lower.startsWith('stu') || currentLoginRole === 'student') && pword === 'student123') {
      STATE.user = { id: 'STU101', username: uname, name: 'Aarav Sharma', role: 'STUDENT', batchId: 'BCA-3-G1' };
      STATE.studentBatch = 'BCA-3-G1';
      loginSuccess = true;
    } else {
      serverErrorMsg = 'Invalid credentials. Please verify your ID and password.';
    }
  }

  if (loginSuccess) {
    const pEl = document.getElementById('auth-password');
    if (pEl) pEl.value = '';
    refreshCaptcha();
    renderUserAuthStatus();
    updateNavLockIndicators();
    closeModal('modal-auth');

    if (STATE.user.role === 'TEACHER') {
      STATE.teacherId = STATE.user.id || 'T01';
      switchDashboard('teacher', true);
      showToast('success', 'Faculty Portal Access', `Welcome, ${STATE.user.name}`);
    } else if (STATE.user.role === 'ADMIN') {
      switchDashboard('admin', true);
      showToast('success', 'Administrative Access', `Welcome, ${STATE.user.name}`);
    } else {
      if (STATE.user.batchId) STATE.studentBatch = STATE.user.batchId;
      switchDashboard('student', true);
      showToast('success', 'Student Portal Access', `Welcome, ${STATE.user.name} (Section ${STATE.studentBatch})`);
    }
    loadAllData();
  } else {
    refreshCaptcha();
    if (errBox) {
      errBox.textContent = serverErrorMsg;
      errBox.style.display = 'block';
    }
  }
}

async function handleLogout() {
  try { await apiCall('/api/auth/logout', 'POST'); } catch (err) {}
  STATE.token = null;
  STATE.user = null;
  localStorage.removeItem('uniplan_token');
  const pEl = document.getElementById('auth-password');
  if (pEl) pEl.value = '';
  refreshCaptcha();
  renderUserAuthStatus();
  updateNavLockIndicators();
  switchDashboard('login', true);
  showToast('info', 'Signed Out', 'You have been signed out of the academic portal.');
}

function openScheduleModal() {
  document.getElementById('sched-clash-warning').style.display = 'none';
  document.getElementById('sched-batch').value = STATE.adminBatch;
  openModal('modal-schedule');
}

async function handleScheduleSubmit(e) {
  e.preventDefault();
  const warningEl = document.getElementById('sched-clash-warning');
  warningEl.style.display = 'none';

  const payload = {
    day: parseInt(document.getElementById('sched-day').value),
    slot: parseInt(document.getElementById('sched-slot').value),
    batchId: document.getElementById('sched-batch').value,
    subjectCode: document.getElementById('sched-subject').value,
    teacherId: document.getElementById('sched-teacher').value,
    roomId: document.getElementById('sched-room').value
  };

  const res = await apiCall('/api/timetable/schedule', 'POST', payload);
  if (res.ok && res.data.success) {
    closeModal('modal-schedule');
    await loadAllData();
  } else {
    warningEl.textContent = res.data?.error || 'Failed to schedule class';
    warningEl.style.display = 'block';
  }
}

function openCancelModalWithSlot(slot) {
  document.getElementById('cancel-day').value = slot.day;
  document.getElementById('cancel-slot').value = slot.slot;
  document.getElementById('cancel-batch').value = slot.batchId;
  document.getElementById('cancel-slot-desc').textContent =
    `Reporting absence for ${slot.subjectCode} (${slot.subjectName}) on ${DAY_NAMES[slot.day]} Period ${slot.slot + 1}.`;
  document.getElementById('cancel-reason').value = '';
  openModal('modal-cancel');
}

function openReportCancellationModal() {
  // Finds first class of teacher to cancel
  const classes = STATE.timetableData.filter(x => x.teacherId === STATE.teacherId && !x.isCancelled);
  if (classes.length > 0) {
    openCancelModalWithSlot(classes[0]);
  } else {
    alert('No active scheduled classes found for this teacher to cancel.');
  }
}

async function handleCancelSubmit(e) {
  e.preventDefault();
  const payload = {
    day: parseInt(document.getElementById('cancel-day').value),
    slot: parseInt(document.getElementById('cancel-slot').value),
    batchId: document.getElementById('cancel-batch').value,
    reason: document.getElementById('cancel-reason').value.trim()
  };

  const targetSlot = STATE.timetableData.find(x => x.day === payload.day && x.slot === payload.slot && x.batchId === payload.batchId);
  if (targetSlot) {
    targetSlot.isCancelled = 1;
    targetSlot.cancelReason = payload.reason || 'Faculty Medical Leave';
  }

  // Record into class history
  recordHistoryEvent('CANCELLED', targetSlot || payload, payload.reason);

  closeModal('modal-cancel');
  refreshActiveDashboardView();

  // Trigger pop-up alert & toast
  openPopupAlert('cancellation', targetSlot || payload);
  showToast('cancellation', 'Class Cancelled', `${targetSlot ? targetSlot.subjectCode : 'Class'} marked as cancelled.`);

  try {
    const res = await apiCall('/api/timetable/cancel', 'POST', payload);
    if (res.ok) await loadAllData();
  } catch (err) {}
}

function openProxyModalWithSlot(slot) {
  document.getElementById('sub-day').value = slot.day;
  document.getElementById('sub-slot').value = slot.slot;
  document.getElementById('sub-batch').value = slot.batchId;
  document.getElementById('sub-slot-desc').textContent =
    `Assign proxy faculty for ${slot.subjectCode} (${slot.subjectName}) on ${DAY_NAMES[slot.day]} Period ${slot.slot + 1}.`;
  document.getElementById('sub-note').value = '';
  openModal('modal-substitute');
}

function openAssignProxyModal() {
  const classes = STATE.timetableData.filter(x => x.teacherId === STATE.teacherId && !x.isCancelled && !x.substituteTeacherId);
  if (classes.length > 0) {
    openProxyModalWithSlot(classes[0]);
  } else {
    alert('No active routine classes available to assign a substitute.');
  }
}

async function handleSubstituteSubmit(e) {
  e.preventDefault();
  const subTeacherId = document.getElementById('sub-teacher').value;
  const payload = {
    day: parseInt(document.getElementById('sub-day').value),
    slot: parseInt(document.getElementById('sub-slot').value),
    batchId: document.getElementById('sub-batch').value,
    substituteTeacherId: subTeacherId,
    note: document.getElementById('sub-note').value.trim()
  };

  const targetSlot = STATE.timetableData.find(x => x.day === payload.day && x.slot === payload.slot && x.batchId === payload.batchId);
  if (targetSlot) {
    targetSlot.substituteTeacherId = subTeacherId;
    targetSlot.substituteTeacherName = getTeacherName(subTeacherId);
    targetSlot.substituteNote = payload.note || 'Covering regular curriculum topic';
  }

  // Record into class history
  recordHistoryEvent('SUBSTITUTED', targetSlot || payload, payload.note);

  closeModal('modal-substitute');
  refreshActiveDashboardView();

  // Trigger pop-up alert & toast
  openPopupAlert('substitution', targetSlot || payload);
  showToast('substitution', 'Substitute Assigned', `${getTeacherName(subTeacherId)} assigned proxy for ${targetSlot ? targetSlot.subjectCode : 'session'}.`);

  try {
    const res = await apiCall('/api/timetable/substitute', 'POST', payload);
    if (res.ok) await loadAllData();
  } catch (err) {}
}

async function handleRestoreSlot(slot) {
  if (!confirm(`Restore ${slot.subjectCode} on ${DAY_NAMES[slot.day]} Period ${slot.slot + 1} to standard routine?`)) return;

  const targetSlot = STATE.timetableData.find(x => x.day === slot.day && x.slot === slot.slot && x.batchId === slot.batchId);
  if (targetSlot) {
    targetSlot.isCancelled = 0;
    targetSlot.cancelReason = '';
    targetSlot.substituteTeacherId = '';
    targetSlot.substituteTeacherName = '';
    targetSlot.substituteNote = '';
  }

  recordHistoryEvent('RESTORED', slot, 'Restored to regular faculty routine');
  showToast('success', 'Class Restored', `${slot.subjectCode} restored to standard routine.`);
  refreshActiveDashboardView();

  try {
    const res = await apiCall('/api/timetable/restore', 'POST', {
      day: slot.day,
      slot: slot.slot,
      batchId: slot.batchId
    });
    if (res.ok) await loadAllData();
  } catch (err) {}
}

async function handleDeleteSlot(slot) {
  if (!confirm(`Remove slot booking for ${slot.subjectCode} on ${DAY_NAMES[slot.day]} Period ${slot.slot + 1}?`)) return;

  const res = await apiCall('/api/timetable/slot', 'DELETE', {
    day: slot.day,
    slot: slot.slot,
    batchId: slot.batchId
  });
  if (res.ok && res.data.success) {
    await loadAllData();
  } else {
    alert(res.data?.error || 'Delete failed');
  }
}

async function triggerAutoScheduler() { openAutoGenerateModal(); }

async function handleAnnouncementSubmit(e) {
  e.preventDefault();
  const payload = {
    title: document.getElementById('ann-title').value.trim(),
    targetRole: document.getElementById('ann-target').value,
    content: document.getElementById('ann-content').value.trim()
  };

  const res = await apiCall('/api/announcements', 'POST', payload);
  if (res.ok && res.data.success) {
    closeModal('modal-announcement');
    alert('Notice broadcasted successfully!');
    await loadAllData();
  } else {
    alert(res.data?.error || 'Notice broadcast failed');
  }
}

/* -------------------------------------------------------------
 * 6. AVAILABILITY MATRIX MODAL (O(1) BITMASK)
 * ------------------------------------------------------------- */
async function openAvailabilityMatrixModal() {
  openModal('modal-availability');
  const res = await apiCall('/api/availability');
  if (res.ok && res.data) {
    STATE.availabilityData = res.data;
    showAvailMatrix('rooms');
  }
}

function showAvailMatrix(mode) {
  const container = document.getElementById('availability-table-container');
  const btnRooms = document.getElementById('btn-avail-rooms');
  const btnTeachers = document.getElementById('btn-avail-teachers');

  if (mode === 'rooms') {
    btnRooms.className = 'btn-primary';
    btnTeachers.className = 'btn-secondary';
    if (!STATE.availabilityData?.rooms) {
      container.innerHTML = '<p style="color:var(--text-muted);">Loading venue data...</p>';
      return;
    }

    container.innerHTML = `
      <table class="avail-table">
        <thead>
          <tr><th>Venue ID & Type</th><th>Day</th><th>P1</th><th>P2</th><th>P3</th><th>P4</th><th>P5</th><th>P6</th><th>P7</th><th>P8</th><th>P9</th><th>P10</th></tr>
        </thead>
        <tbody>
          ${STATE.availabilityData.rooms.map(r => `
            <tr>
              <td rowspan="6" style="vertical-align: top; background: #FAFAFA; border-right: 1px solid var(--border-color);">
                <strong>${r.id}</strong><br><small style="color:var(--text-muted);">${r.type}</small>
              </td>
              ${renderDayRowsForResource(r.days)}
          `).join('')}
        </tbody>
      </table>
    `;
  } else {
    btnRooms.className = 'btn-secondary';
    btnTeachers.className = 'btn-primary';
    if (!STATE.availabilityData?.teachers) {
      container.innerHTML = '<p style="color:var(--text-muted);">Loading teacher data...</p>';
      return;
    }

    container.innerHTML = `
      <table class="avail-table">
        <thead>
          <tr><th>Faculty Member</th><th>Day</th><th>P1</th><th>P2</th><th>P3</th><th>P4</th><th>P5</th><th>P6</th><th>P7</th><th>P8</th><th>P9</th><th>P10</th></tr>
        </thead>
        <tbody>
          ${STATE.availabilityData.teachers.map(t => `
            <tr>
              <td rowspan="6" style="vertical-align: top; background: #FAFAFA; border-right: 1px solid var(--border-color);">
                <strong>${t.id}</strong><br><small style="color:var(--text-muted);">${t.name}</small>
              </td>
              ${renderDayRowsForResource(t.days)}
          `).join('')}
        </tbody>
      </table>
    `;
  }
}

function renderDayRowsForResource(daysMatrix) {
  let html = '';
  for (let d = 0; d < 6; d++) {
    if (d > 0) html += '<tr>';
    html += `<td><strong>${DAY_NAMES[d]}</strong></td>`;
    const numSlots = (daysMatrix && daysMatrix[d]) ? daysMatrix[d].length : 10;
    for (let s = 0; s < numSlots; s++) {
      const isBooked = (daysMatrix && daysMatrix[d]) ? daysMatrix[d][s] : 0;
      html += `<td><span class="${isBooked ? 'avail-tag-booked' : 'avail-tag-free'}">${isBooked ? 'BUSY' : 'FREE'}</span></td>`;
    }
    html += '</tr>';
  }
  return html;
}

function exportTimetableFile() {
  window.open('/api/timetable/export', '_blank');
}

/* -------------------------------------------------------------
 * HELPER UTILITIES
 * ------------------------------------------------------------- */
function setElText(id, val) {
  const el = document.getElementById(id);
  if (el) el.textContent = val !== undefined && val !== null ? val : '--';
}

function escapeHtml(text) {
  if (!text) return '';
  return String(text)
    .replace(/&/g, '&amp;')
    .replace(/</g, '&lt;')
    .replace(/>/g, '&gt;')
    .replace(/"/g, '&quot;')
    .replace(/'/g, '&#039;');
}

/* =============================================================================
 * NEW FEATURE MODULES:
 * 1. Real-Time Live Class Engine & Pulsing Status System
 * 2. Real-Time Time Simulator & Period Clock
 * 3. Pop-up Alerts Engine (Upcoming, Cancellation, Substitution)
 * 4. Floating Toast Notification System
 * 5. Notifications Center
 * 6. University Class History Engine
 * 7. Real-Time Classroom Availability Hub (21 Academic Venues)
 * ============================================================================= */

/* -------------------------------------------------------------
 * 1. REAL-TIME LIVE CLASS ENGINE & CLOCK
 * ------------------------------------------------------------- */
function getLiveClassState() {
  let dayIndex = 0, slotIndex = -1, minsRemaining = 0, progressPercent = 0;
  let isBreak = false, breakName = '', nextSlotIndex = 0;

  if (STATE.simulatedTime && STATE.simulatedTime.enabled) {
    dayIndex = STATE.simulatedTime.day;
    slotIndex = STATE.simulatedTime.slot;
    minsRemaining = 24;
    progressPercent = 56;
    nextSlotIndex = (slotIndex + 1) % 10;
  } else {
    const now = new Date();
    dayIndex = (now.getDay() + 6) % 7; // Monday=0 ... Saturday=5, Sunday=6
    const totalMins = now.getHours() * 60 + now.getMinutes();

    const slots = [
      { s: 0, start: 8 * 60, end: 8 * 60 + 55 },
      { s: 1, start: 8 * 60 + 55, end: 9 * 60 + 50 },
      { break: true, start: 9 * 60 + 50, end: 10 * 60 + 10, name: 'Morning Recess' },
      { s: 2, start: 10 * 60 + 10, end: 11 * 60 + 5 },
      { s: 3, start: 11 * 60 + 5, end: 12 * 60 },
      { s: 4, start: 12 * 60, end: 12 * 60 + 55 },
      { break: true, start: 12 * 60 + 55, end: 13 * 60 + 10, name: 'Lunch Break' },
      { s: 5, start: 13 * 60 + 10, end: 14 * 60 + 5 },
      { s: 6, start: 14 * 60 + 5, end: 15 * 60 },
      { break: true, start: 15 * 60, end: 15 * 60 + 10, name: 'Afternoon Tea Break' },
      { s: 7, start: 15 * 60 + 10, end: 16 * 60 + 5 },
      { s: 8, start: 16 * 60 + 5, end: 17 * 60 },
      { s: 9, start: 17 * 60, end: 17 * 60 + 55 }
    ];

    if (dayIndex >= 0 && dayIndex < 6) {
      for (const item of slots) {
        if (totalMins >= item.start && totalMins < item.end) {
          if (item.break) {
            isBreak = true;
            breakName = item.name;
          } else {
            slotIndex = item.s;
            minsRemaining = Math.max(1, item.end - totalMins);
            const elapsed = totalMins - item.start;
            progressPercent = Math.min(100, Math.round((elapsed / 55) * 100));
          }
          break;
        }
      }

      for (const item of slots) {
        if (!item.break && totalMins < item.start) {
          nextSlotIndex = item.s;
          break;
        }
      }
    }
  }

  return {
    dayIndex,
    slotIndex,
    isBreak,
    breakName,
    minsRemaining,
    progressPercent,
    nextSlotIndex,
    isSimulated: Boolean(STATE.simulatedTime && STATE.simulatedTime.enabled)
  };
}

function renderLiveBannerAndSimulator(role = 'student') {
  const bannerEl = document.getElementById(`${role}-live-banner`);
  const stripEl = document.getElementById(`${role}-sim-strip`);
  if (!bannerEl) return;

  const live = getLiveClassState();
  const dayName = (live.dayIndex >= 0 && live.dayIndex < 6) ? DAY_NAMES[live.dayIndex] : 'Sunday';

  let activeClass = null;
  if (live.dayIndex >= 0 && live.dayIndex < 6 && live.slotIndex >= 0) {
    if (role === 'login') {
    titleEl.textContent = 'Portal Access';
    addSidebarItem(menuEl, 'login-auth', '🔐', 'Portal Authentication', true, () => switchDashboard('login', true));
    addSidebarItem(menuEl, 'login-student', '🎓', 'Student Portal', false, () => { selectLoginRole('student'); switchDashboard('login', true); });
    addSidebarItem(menuEl, 'login-teacher', '👨‍🏫', 'Faculty Portal', false, () => { selectLoginRole('teacher'); switchDashboard('login', true); });
    addSidebarItem(menuEl, 'login-admin', '🛡️', 'Administrator Portal', false, () => { selectLoginRole('admin'); switchDashboard('login', true); });
    addSidebarItem(menuEl, 'login-guest', '👥', 'Guest Student View', false, () => continueAsGuestStudent());
  } else if (role === 'student') {
      activeClass = STATE.timetableData.find(x => x.batchId === STATE.studentBatch && x.day === live.dayIndex && x.slot === live.slotIndex);
    } else if (role === 'teacher') {
      activeClass = STATE.timetableData.find(x => (x.teacherId === STATE.teacherId || x.substituteTeacherId === STATE.teacherId) && x.day === live.dayIndex && x.slot === live.slotIndex);
    } else if (role === 'admin') {
      const ongoing = STATE.timetableData.filter(x => x.day === live.dayIndex && x.slot === live.slotIndex && !x.isCancelled);
      activeClass = ongoing.length > 0 ? {
        isCampusOverview: true,
        count: ongoing.length,
        ongoingList: ongoing
      } : null;
    }
  }

  // Render Live Banner
  if (activeClass && !activeClass.isCampusOverview) {
    if (activeClass.isCancelled) {
      bannerEl.className = 'live-status-banner';
      bannerEl.style.borderLeftColor = '#BE123C';
      bannerEl.innerHTML = `
        <div class="live-banner-left">
          <div class="live-badge-box" style="background:#FFE4E6; color:#BE123C;">
            <span class="live-pulse-dot" style="background:#BE123C;"></span>
            CANCELLED PERIOD
          </div>
          <div class="live-banner-info">
            <h3>⚠️ ${escapeHtml(activeClass.subjectCode)} — ${escapeHtml(activeClass.subjectName)} is CANCELLED</h3>
            <p>Reason: <strong>${escapeHtml(activeClass.cancelReason || 'Faculty Medical Leave')}</strong> • Scheduled in ${activeClass.roomId}</p>
          </div>
        </div>
        <div class="live-banner-right">
          <div class="live-timer-box">
            <div class="live-timer-label">${PERIOD_TIMES[live.slotIndex]}</div>
            <div class="live-timer-countdown">Free Period</div>
          </div>
          <button class="btn-danger" style="font-size:11px; padding:4px 8px;" onclick="openPopupAlert('cancellation', ${JSON.stringify(activeClass).replace(/"/g, '&quot;')})">View Details</button>
        </div>
      `;
    } else {
      const isSub = Boolean(activeClass.substituteTeacherId);
      const facultyText = isSub
        ? `🔄 Proxy Faculty: <strong>${escapeHtml(activeClass.substituteTeacherName || activeClass.substituteTeacherId)}</strong> (regular: ${escapeHtml(activeClass.teacherName)})`
        : `👨‍🏫 Faculty: <strong>${escapeHtml(activeClass.teacherName)}</strong>`;

      bannerEl.className = 'live-status-banner';
      bannerEl.style.borderLeftColor = isSub ? '#D97706' : '#E11D48';
      bannerEl.innerHTML = `
        <div class="live-banner-left">
          <div class="live-badge-box" style="${isSub ? 'background:#FEF3C7; color:#92400E;' : ''}">
            <span class="live-pulse-dot" style="${isSub ? 'background:#D97706;' : ''}"></span>
            🔴 LIVE CLASS IN PROGRESS
          </div>
          <div class="live-banner-info">
            <h3><span class="meta-tag">${activeClass.subjectCode}</span> ${escapeHtml(activeClass.subjectName)}</h3>
            <p>
              <span class="meta-tag">Room: ${activeClass.roomId}</span>
              <span class="meta-tag">Sec: ${activeClass.batchId}</span>
              ${facultyText}
            </p>
          </div>
        </div>
        <div class="live-banner-right">
          <div class="live-timer-box">
            <div class="live-timer-label">Period ${live.slotIndex + 1} (${PERIOD_TIMES[live.slotIndex]})</div>
            <div class="live-timer-countdown">⏱️ ${live.minsRemaining} mins remaining</div>
            <div class="live-progress-container" title="${live.progressPercent}% elapsed">
              <div class="live-progress-bar" style="width: ${live.progressPercent}%;"></div>
            </div>
          </div>
          <button class="btn-primary" style="font-size:11px; padding:5px 10px;" onclick="scrollToLiveCell()">Locate in Grid</button>
        </div>
      `;
    }
  } else if (activeClass && activeClass.isCampusOverview) {
    bannerEl.className = 'live-status-banner';
    bannerEl.style.borderLeftColor = '#15803D';
    bannerEl.innerHTML = `
      <div class="live-banner-left">
        <div class="live-badge-box" style="background:#DCFCE7; color:#15803D;">
          <span class="live-pulse-dot" style="background:#16A34A;"></span>
          🔴 CAMPUS IN SESSION
        </div>
        <div class="live-banner-info">
          <h3>${activeClass.count} University Classes Currently In Session</h3>
          <p>Period ${live.slotIndex + 1} (${PERIOD_TIMES[live.slotIndex]}) • Monitored across all 21 academic venues</p>
        </div>
      </div>
      <div class="live-banner-right">
        <div class="live-timer-box">
          <div class="live-timer-label">Time Remaining</div>
          <div class="live-timer-countdown">⏱️ ${live.minsRemaining} mins left</div>
          <div class="live-progress-container">
            <div class="live-progress-bar" style="width: ${live.progressPercent}%; background:#16A34A;"></div>
          </div>
        </div>
        <button class="btn-primary" style="font-size:11.5px; padding:6px 12px;" onclick="openClassroomAvailabilityModal()">Check Room Occupancy</button>
      </div>
    `;
  } else {
    let nextMsg = 'No active lectures scheduled right now.';
    if (live.isBreak) {
      nextMsg = `☕ ${live.breakName} in progress. Classes resume shortly.`;
    } else if (live.dayIndex === 6) {
      nextMsg = 'Campus is closed on Sunday. Standard weekly sessions resume Monday 08:00 AM.';
    }

    bannerEl.className = 'live-status-banner no-live';
    bannerEl.innerHTML = `
      <div class="live-banner-left">
        <div class="live-badge-box offline">
          ⚪ STANDBY / RECESS
        </div>
        <div class="live-banner-info">
          <h3>No Live Class In Session Right Now</h3>
          <p>${nextMsg} (Use the Time Simulator below to test any period!)</p>
        </div>
      </div>
      <div class="live-banner-right">
        <div class="live-timer-box">
          <div class="live-timer-label">${dayName} Schedule</div>
          <div class="live-timer-countdown" style="color:var(--text-muted); font-size:12px;">Next: Period ${live.nextSlotIndex + 1} (${PERIOD_TIMES[live.nextSlotIndex]})</div>
        </div>
      </div>
    `;
  }

  // Render Simulation Strip
  if (stripEl) {
    const isSim = Boolean(STATE.simulatedTime && STATE.simulatedTime.enabled);
    stripEl.innerHTML = `
      <div class="sim-strip-left">
        <span>⏰ Live Time Engine:</span>
        <span class="${isSim ? 'sim-badge-active' : ''}">
          ${isSim ? `⚡ SIMULATING: ${DAY_NAMES[STATE.simulatedTime.day]} Period ${STATE.simulatedTime.slot + 1} (${PERIOD_TIMES[STATE.simulatedTime.slot]})` : `Real Clock: ${dayName} • Period ${live.slotIndex >= 0 ? `P${live.slotIndex + 1}` : 'Off-Hours'}`}
        </span>
      </div>
      <div class="sim-strip-right">
        <label style="font-size:11px; font-weight:600;">Test Period Simulator:</label>
        <select id="${role}-sim-day" class="form-select" style="padding:2px 8px; font-size:11px;">
          <option value="0" ${STATE.simulatedTime.day === 0 ? 'selected' : ''}>Monday</option>
          <option value="1" ${STATE.simulatedTime.day === 1 ? 'selected' : ''}>Tuesday</option>
          <option value="2" ${STATE.simulatedTime.day === 2 ? 'selected' : ''}>Wednesday</option>
          <option value="3" ${STATE.simulatedTime.day === 3 ? 'selected' : ''}>Thursday</option>
          <option value="4" ${STATE.simulatedTime.day === 4 ? 'selected' : ''}>Friday</option>
          <option value="5" ${STATE.simulatedTime.day === 5 ? 'selected' : ''}>Saturday</option>
        </select>
        <select id="${role}-sim-slot" class="form-select" style="padding:2px 8px; font-size:11px;">
          ${PERIOD_TIMES.map((t, idx) => `<option value="${idx}" ${STATE.simulatedTime.slot === idx ? 'selected' : ''}>P${idx + 1} (${t.split(' - ')[0]})</option>`).join('')}
        </select>
        <button type="button" class="btn-primary" style="padding:3px 10px; font-size:11px;" onclick="applySimulation('${role}')">Set Live</button>
        ${isSim ? `<button type="button" class="btn-secondary" style="padding:3px 8px; font-size:11px;" onclick="resetSimulation()">Reset Real Clock</button>` : ''}
      </div>
    `;
  }
}

function applySimulation(role) {
  const dEl = document.getElementById(`${role}-sim-day`);
  const sEl = document.getElementById(`${role}-sim-slot`);
  if (!dEl || !sEl) return;

  STATE.simulatedTime.enabled = true;
  STATE.simulatedTime.day = parseInt(dEl.value, 10);
  STATE.simulatedTime.slot = parseInt(sEl.value, 10);

  // Sync Availability selection to this slot
  STATE.availDay = STATE.simulatedTime.day;
  STATE.availSlot = STATE.simulatedTime.slot;

  showToast('upcoming', 'Simulation Mode Activated', `Simulating ${DAY_NAMES[STATE.simulatedTime.day]} Period ${STATE.simulatedTime.slot + 1}`);
  refreshActiveDashboardView();
  checkForUpcomingAlerts(true);
}

function resetSimulation() {
  STATE.simulatedTime.enabled = false;
  showToast('success', 'Real Clock Restored', 'Synchronized back to system wall clock.');
  refreshActiveDashboardView();
}

function scrollToLiveSection(role) {
  const el = document.getElementById(`${role}-live-banner`);
  if (el) {
    el.scrollIntoView({ behavior: 'smooth', block: 'center' });
    el.style.transform = 'scale(1.02)';
    setTimeout(() => { el.style.transform = 'scale(1)'; }, 400);
  }
}

function scrollToLiveCell() {
  const cell = document.querySelector('.timetable-slot-cell.is-live-class-cell');
  if (cell) {
    cell.scrollIntoView({ behavior: 'smooth', block: 'center' });
    cell.style.animation = 'none';
    setTimeout(() => { cell.style.animation = 'liveCellPulse 2.5s infinite alternate'; }, 50);
  }
}

/* -------------------------------------------------------------
 * 2. POP-UP ALERTS ENGINE (UPCOMING, CANCELLATION, SUBSTITUTION)
 * ------------------------------------------------------------- */
function openPopupAlert(type, data) {
  const modal = document.getElementById('modal-popup-alert');
  const header = document.getElementById('popup-alert-header');
  const icon = document.getElementById('popup-alert-icon');
  const title = document.getElementById('popup-alert-title');
  const badge = document.getElementById('popup-alert-badge');
  const subjectEl = document.getElementById('popup-alert-subject');
  const descEl = document.getElementById('popup-alert-desc');
  const bannerEl = document.getElementById('popup-alert-banner');
  const slotEl = document.getElementById('popup-info-slot');
  const roomEl = document.getElementById('popup-info-room');
  const batchEl = document.getElementById('popup-info-batch');
  const facultyEl = document.getElementById('popup-info-faculty');
  const actionBtn = document.getElementById('btn-popup-action');

  if (!modal) return;

  STATE.activePopupAlert = { type, data };

  if (type === 'cancellation') {
    header.className = 'popup-header popup-cancellation';
    icon.textContent = '🚨';
    title.textContent = 'URGENT: Class Cancellation Alert';
    badge.className = 'badge-history-status status-cancelled';
    badge.textContent = 'CLASS CANCELLED';
    subjectEl.textContent = `${data.subjectCode} — ${data.subjectName || 'Course Lecture'}`;
    descEl.textContent = `Please take note that this lecture has been CANCELLED by the department.`;
    bannerEl.style.display = 'block';
    bannerEl.className = 'popup-reason-banner';
    bannerEl.innerHTML = `<strong>Official Reason:</strong> ${escapeHtml(data.reason || data.cancelReason || 'Faculty Medical Leave / University Duty')}`;
    slotEl.textContent = `${DAY_NAMES[data.day]} • Period ${data.slot + 1} (${PERIOD_TIMES[data.slot]})`;
    roomEl.textContent = `${data.roomId} (${getRoomType(data.roomId)})`;
    batchEl.textContent = data.batchId;
    facultyEl.textContent = data.teacherName || data.faculty;
    actionBtn.textContent = 'Acknowledge Notice';
    actionBtn.onclick = () => {
      closeModal('modal-popup-alert');
      showToast('success', 'Notice Acknowledged', `Class cancellation for ${data.subjectCode} recorded.`);
    };
  } else if (type === 'substitution') {
    header.className = 'popup-header popup-substitution';
    icon.textContent = '🔄';
    title.textContent = 'Faculty Substitution / Proxy Notice';
    badge.className = 'badge-history-status status-substituted';
    badge.textContent = 'SUBSTITUTE FACULTY ASSIGNED';
    subjectEl.textContent = `${data.subjectCode} — ${data.subjectName || 'Course Lecture'}`;
    descEl.textContent = `A substitute faculty arrangement has been officially allocated.`;
    bannerEl.style.display = 'block';
    bannerEl.className = 'popup-sub-banner';
    bannerEl.innerHTML = `<strong>Substitute Instructor:</strong> ${escapeHtml(data.substituteTeacherName || data.substituteTeacherId)}<br><strong>Instructional Note:</strong> ${escapeHtml(data.substituteNote || 'Standard curriculum topic continuation')}`;
    slotEl.textContent = `${DAY_NAMES[data.day]} • Period ${data.slot + 1} (${PERIOD_TIMES[data.slot]})`;
    roomEl.textContent = `${data.roomId} (${getRoomType(data.roomId)})`;
    batchEl.textContent = data.batchId;
    facultyEl.textContent = `${data.teacherName} ➔ Proxy: ${data.substituteTeacherName || data.substituteTeacherId}`;
    actionBtn.textContent = 'Acknowledge & View Routine';
    actionBtn.onclick = () => {
      closeModal('modal-popup-alert');
      showToast('success', 'Substitute Verified', `Proxy details for ${data.subjectCode} acknowledged.`);
    };
  } else {
    // Upcoming
    header.className = 'popup-header popup-upcoming';
    icon.textContent = '🔔';
    title.textContent = 'Upcoming Academic Class Reminder';
    badge.className = 'badge-history-status status-scheduled';
    badge.textContent = 'UPCOMING CLASS STARTING SOON';
    subjectEl.textContent = `${data.subjectCode} — ${data.subjectName || 'Course Lecture'}`;
    descEl.textContent = `Your next scheduled lecture is commencing shortly. Please proceed to the assigned venue.`;
    bannerEl.style.display = 'none';
    slotEl.textContent = `${DAY_NAMES[data.day]} • Period ${data.slot + 1} (${PERIOD_TIMES[data.slot]})`;
    roomEl.textContent = `${data.roomId} (${getRoomType(data.roomId)})`;
    batchEl.textContent = data.batchId;
    facultyEl.textContent = data.substituteTeacherName ? `Proxy: ${data.substituteTeacherName}` : (data.teacherName || data.faculty);
    actionBtn.textContent = 'View in Timetable Grid';
    actionBtn.onclick = () => {
      closeModal('modal-popup-alert');
      switchDashboard('student');
      showStudentSubview('timetable');
    };
  }

  openModal('modal-popup-alert');
}

function handlePopupPrimaryAction() {
  closeModal('modal-popup-alert');
}

function showToast(type, title, message) {
  const container = document.getElementById('toast-container');
  if (!container) return;

  const toast = document.createElement('div');
  toast.className = `toast-item toast-${type}`;

  let icon = '🔔';
  if (type === 'cancellation') icon = '🚨';
  if (type === 'substitution') icon = '🔄';
  if (type === 'success') icon = '✅';

  toast.innerHTML = `
    <span class="toast-icon">${icon}</span>
    <div class="toast-content">
      <div class="toast-title">${escapeHtml(title)}</div>
      <div class="toast-message">${escapeHtml(message)}</div>
    </div>
    <button type="button" class="toast-close-btn" onclick="this.parentElement.remove()">&times;</button>
  `;

  container.appendChild(toast);
  setTimeout(() => {
    if (toast.parentElement) {
      toast.style.transition = 'opacity 0.4s ease, transform 0.4s ease';
      toast.style.opacity = '0';
      toast.style.transform = 'translateX(110%)';
      setTimeout(() => toast.remove(), 400);
    }
  }, 6000);
}

function triggerTestAlert(type) {
  closeModal('modal-notifications-center');

  if (type === 'upcoming') {
    const nextSlot = STATE.timetableData.find(x => x.batchId === STATE.studentBatch && !x.isCancelled) || {
      subjectCode: 'TBC301',
      subjectName: 'Introduction to Data Structures',
      day: 4,
      slot: 2,
      roomId: 'CR1',
      batchId: STATE.studentBatch,
      teacherName: 'Dr. Pramod Mehra'
    };
    openPopupAlert('upcoming', nextSlot);
    showToast('upcoming', 'Upcoming Class Alert', `${nextSlot.subjectCode} starts in 15 mins in ${nextSlot.roomId}`);
  } else if (type === 'cancellation') {
    const cancSlot = STATE.timetableData.find(x => x.batchId === STATE.studentBatch && x.isCancelled) || {
      subjectCode: 'PBC301',
      subjectName: 'Introduction to Data Structures Lab',
      day: 4,
      slot: 3,
      roomId: 'PBC-LAB',
      batchId: STATE.studentBatch,
      teacherName: 'Dr. Pramod Mehra',
      cancelReason: 'Faculty on official University Inspection committee leave'
    };
    openPopupAlert('cancellation', cancSlot);
    showToast('cancellation', 'Class Cancelled', `${cancSlot.subjectCode} on ${DAY_NAMES[cancSlot.day]} cancelled.`);
  } else if (type === 'substitution') {
    const subSlot = STATE.timetableData.find(x => x.batchId === STATE.studentBatch && x.substituteTeacherId) || {
      subjectCode: 'TBC302',
      subjectName: 'Introduction to Database Management System',
      day: 4,
      slot: 1,
      roomId: 'CR4',
      batchId: STATE.studentBatch,
      teacherName: 'Dr. K. C. Purohit',
      substituteTeacherName: 'Dr. Amit Kumar',
      substituteTeacherId: 'T03',
      substituteNote: 'Continuing Normal Forms & BCNF decomposition examples'
    };
    openPopupAlert('substitution', subSlot);
    showToast('substitution', 'Substitute Faculty Assigned', `Dr. Amit Kumar taking ${subSlot.subjectCode} for section ${subSlot.batchId}`);
  }
}

/* -------------------------------------------------------------
 * 3. NOTIFICATION CENTER & POP-UP ALERTS
 * ------------------------------------------------------------- */
function openNotificationsCenter() {
  renderNotificationsList();
  openModal('modal-notifications-center');
}

function renderNotificationsList() {
  const container = document.getElementById('notif-center-list');
  const badgePill = document.getElementById('notif-badge-pill');
  if (!container) return;

  const currentBatchSlots = STATE.timetableData.filter(x => x.batchId === STATE.studentBatch);
  const cancelled = currentBatchSlots.filter(x => x.isCancelled);
  const substituted = currentBatchSlots.filter(x => x.substituteTeacherId && !x.isCancelled);
  const live = getLiveClassState();
  const upcoming = currentBatchSlots.filter(x => x.day === live.dayIndex && x.slot > live.slotIndex && !x.isCancelled);

  const totalCount = cancelled.length + substituted.length + (upcoming.length > 0 ? 1 : 0);
  if (badgePill) {
    badgePill.textContent = totalCount > 0 ? totalCount : '0';
    badgePill.style.display = totalCount > 0 ? 'inline-block' : 'none';
  }

  let html = '';

  if (cancelled.length === 0 && substituted.length === 0 && upcoming.length === 0) {
    html = `<p style="color:var(--text-muted); font-size:12.5px; padding:12px; text-align:center;">No pending alerts or notifications for section ${STATE.studentBatch}.</p>`;
  } else {
    cancelled.forEach(s => {
      html += `
        <div style="background:#FFF1F2; border:1px solid #FECDD3; border-left:4px solid #BE123C; border-radius:6px; padding:12px; margin-bottom:10px;">
          <div style="display:flex; justify-content:space-between; align-items:flex-start;">
            <div>
              <span class="badge-history-status status-cancelled">CLASS CANCELLED</span>
              <h4 style="font-size:13.5px; font-weight:700; color:#9F1239; margin-top:4px;">${s.subjectCode} — ${s.subjectName}</h4>
              <p style="font-size:12px; color:#475569; margin:4px 0;">${DAY_NAMES[s.day]} Period ${s.slot + 1} (${PERIOD_TIMES[s.slot]}) • Room: ${s.roomId}</p>
              <div style="font-size:11.5px; color:#9F1239;"><strong>Reason:</strong> ${escapeHtml(s.cancelReason || 'Faculty Medical Leave')}</div>
            </div>
            <button class="btn-danger" style="font-size:11px; padding:3px 8px;" onclick="openPopupAlert('cancellation', ${JSON.stringify(s).replace(/"/g, '&quot;')})">Popup</button>
          </div>
        </div>
      `;
    });

    substituted.forEach(s => {
      html += `
        <div style="background:#FEF3C7; border:1px solid #FDE68A; border-left:4px solid #D97706; border-radius:6px; padding:12px; margin-bottom:10px;">
          <div style="display:flex; justify-content:space-between; align-items:flex-start;">
            <div>
              <span class="badge-history-status status-substituted">SUBSTITUTE FACULTY</span>
              <h4 style="font-size:13.5px; font-weight:700; color:#92400E; margin-top:4px;">${s.subjectCode} — ${s.subjectName}</h4>
              <p style="font-size:12px; color:#475569; margin:4px 0;">${DAY_NAMES[s.day]} Period ${s.slot + 1} • Proxy: <strong>${escapeHtml(s.substituteTeacherName || s.substituteTeacherId)}</strong> (for ${s.teacherName})</p>
              <div style="font-size:11.5px; color:#92400E;"><strong>Note:</strong> ${escapeHtml(s.substituteNote || 'Standard syllabus continuation')}</div>
            </div>
            <button class="btn-gold" style="font-size:11px; padding:3px 8px;" onclick="openPopupAlert('substitution', ${JSON.stringify(s).replace(/"/g, '&quot;')})">Popup</button>
          </div>
        </div>
      `;
    });

    upcoming.slice(0, 2).forEach(s => {
      html += `
        <div style="background:#EFF6FF; border:1px solid #BFDBFE; border-left:4px solid #2563EB; border-radius:6px; padding:12px; margin-bottom:10px;">
          <div style="display:flex; justify-content:space-between; align-items:flex-start;">
            <div>
              <span class="badge-history-status status-scheduled">UPCOMING CLASS</span>
              <h4 style="font-size:13.5px; font-weight:700; color:#1E40AF; margin-top:4px;">${s.subjectCode} — ${s.subjectName}</h4>
              <p style="font-size:12px; color:#475569; margin:4px 0;">Today Period ${s.slot + 1} (${PERIOD_TIMES[s.slot]}) • Room: ${s.roomId}</p>
              <div style="font-size:11.5px; color:#1E40AF;"><strong>Faculty:</strong> ${escapeHtml(s.teacherName)}</div>
            </div>
            <button class="btn-primary" style="font-size:11px; padding:3px 8px;" onclick="openPopupAlert('upcoming', ${JSON.stringify(s).replace(/"/g, '&quot;')})">Popup</button>
          </div>
        </div>
      `;
    });
  }

  container.innerHTML = html;
}

function clearAllNotifications() {
  showToast('success', 'Notifications Cleared', 'All notification badges acknowledged.');
  const badgePill = document.getElementById('notif-badge-pill');
  if (badgePill) badgePill.textContent = '0';
}

function checkForUpcomingAlerts(silent = false) {
  const live = getLiveClassState();
  if (live.dayIndex >= 0 && live.dayIndex < 6) {
    const upcoming = STATE.timetableData.find(x => x.batchId === STATE.studentBatch && x.day === live.dayIndex && x.slot >= live.slotIndex && !x.isCancelled);
    if (upcoming && !silent) {
      showToast('upcoming', 'Upcoming Lecture Today', `${upcoming.subjectCode} (${upcoming.subjectName}) in ${upcoming.roomId}`);
    }
  }
}

/* -------------------------------------------------------------
 * 4. CLASS HISTORY ENGINE
 * ------------------------------------------------------------- */
const DEFAULT_CLASS_HISTORY = [
  {
    id: 'HIST-001',
    timestamp: '17-Nov-2026 08:50 AM',
    day: 0,
    dayName: 'Monday',
    slot: 0,
    slotTime: '08:00 - 08:55 AM',
    batchId: 'BCA-3-G1',
    subjectCode: 'TBC301',
    subjectName: 'Introduction to Data Structures',
    teacherId: 'T01',
    teacherName: 'Dr. Pramod Mehra',
    substituteTeacherId: '',
    substituteTeacherName: '',
    roomId: 'CR1',
    status: 'COMPLETED',
    remarks: 'Covered Asymptotic Notations & Space Complexity analysis. 54 students attended.'
  },
  {
    id: 'HIST-002',
    timestamp: '17-Nov-2026 10:05 AM',
    day: 0,
    dayName: 'Monday',
    slot: 1,
    slotTime: '08:55 - 09:50 AM',
    batchId: 'BCA-3-G1',
    subjectCode: 'TBC302',
    subjectName: 'Introduction to Database Management System',
    teacherId: 'T02',
    teacherName: 'Dr. K. C. Purohit',
    substituteTeacherId: '',
    substituteTeacherName: '',
    roomId: 'CR1',
    status: 'COMPLETED',
    remarks: 'Relational Data Model & Integrity Constraints discussed.'
  },
  {
    id: 'HIST-003',
    timestamp: '18-Nov-2026 11:10 AM',
    day: 1,
    dayName: 'Tuesday',
    slot: 2,
    slotTime: '10:10 - 11:05 AM',
    batchId: 'BCA-3-G1',
    subjectCode: 'TBC303',
    subjectName: 'Digital Logic Design',
    teacherId: 'T03',
    teacherName: 'Dr. Amit Kumar',
    substituteTeacherId: '',
    substituteTeacherName: '',
    roomId: 'CR1',
    status: 'COMPLETED',
    remarks: 'Karnaugh Maps (K-Maps) 4-variable simplification.'
  },
  {
    id: 'HIST-004',
    timestamp: '18-Nov-2026 12:15 PM',
    day: 1,
    dayName: 'Tuesday',
    slot: 3,
    slotTime: '11:05 - 12:00 PM',
    batchId: 'BCA-3-G1',
    subjectCode: 'PBC301',
    subjectName: 'Introduction to Data Structures Lab',
    teacherId: 'T01',
    teacherName: 'Dr. Pramod Mehra',
    substituteTeacherId: '',
    substituteTeacherName: '',
    roomId: 'PBC-LAB',
    status: 'CANCELLED',
    remarks: 'Cancelled due to faculty emergency medical consultation.'
  },
  {
    id: 'HIST-005',
    timestamp: '19-Nov-2026 09:00 AM',
    day: 2,
    dayName: 'Wednesday',
    slot: 0,
    slotTime: '08:00 - 08:55 AM',
    batchId: 'BCA-3-G1',
    subjectCode: 'TBC311',
    subjectName: 'Foundations of Artificial Intelligence',
    teacherId: 'T04',
    teacherName: 'Dr. D. C. Dobhal',
    substituteTeacherId: 'T07',
    substituteTeacherName: 'Dr. Varsha Mittal',
    roomId: 'CR1',
    status: 'SUBSTITUTED',
    remarks: 'Dr. Varsha Mittal conducted proxy lecture on State Space Search.'
  },
  {
    id: 'HIST-006',
    timestamp: '19-Nov-2026 10:15 AM',
    day: 2,
    dayName: 'Wednesday',
    slot: 1,
    slotTime: '08:55 - 09:50 AM',
    batchId: 'MCA-1-G1',
    subjectCode: 'BBC111',
    subjectName: 'Basic Mathematics - I',
    teacherId: 'T05',
    teacherName: 'Mr. Yogesh',
    substituteTeacherId: '',
    substituteTeacherName: '',
    roomId: 'LT3',
    status: 'COMPLETED',
    remarks: 'Matrix Eigenvalues & Eigenvectors theorem proofs.'
  },
  {
    id: 'HIST-007',
    timestamp: '20-Nov-2026 08:55 AM',
    day: 3,
    dayName: 'Thursday',
    slot: 0,
    slotTime: '08:00 - 08:55 AM',
    batchId: 'BCA-3-G1',
    subjectCode: 'TBC304',
    subjectName: 'Skills for Career Success - I',
    teacherId: 'T06',
    teacherName: 'Mr. J. Bhatt',
    substituteTeacherId: '',
    substituteTeacherName: '',
    roomId: 'CR1',
    status: 'COMPLETED',
    remarks: 'Professional Resume Building & Behavioral Interview skills.'
  },
  {
    id: 'HIST-008',
    timestamp: '20-Nov-2026 10:00 AM',
    day: 3,
    dayName: 'Thursday',
    slot: 1,
    slotTime: '08:55 - 09:50 AM',
    batchId: 'BCA-3-G2',
    subjectCode: 'TBC302',
    subjectName: 'Introduction to Database Management System',
    teacherId: 'T02',
    teacherName: 'Dr. K. C. Purohit',
    substituteTeacherId: 'T03',
    substituteTeacherName: 'Dr. Amit Kumar',
    roomId: 'CR4',
    status: 'SUBSTITUTED',
    remarks: 'Proxy instructor engaged for SQL Group By & Having clauses.'
  }
];

function initClassHistory() {
  const saved = localStorage.getItem('uniplan_class_history_v2');
  if (saved) {
    try {
      STATE.classHistory = JSON.parse(saved);
      return;
    } catch (e) {}
  }
  STATE.classHistory = [...DEFAULT_CLASS_HISTORY];
  localStorage.setItem('uniplan_class_history_v2', JSON.stringify(STATE.classHistory));
}

function recordHistoryEvent(type, slotData, remarks) {
  const now = new Date();
  const timeStr = `${now.getDate()}-${DAY_NAMES[(now.getDay() + 6) % 7]}-${now.getFullYear()} ${now.toLocaleTimeString([], { hour: '2-digit', minute: '2-digit' })}`;

  const entry = {
    id: `HIST-${Date.now().toString().slice(-4)}`,
    timestamp: timeStr,
    day: slotData.day !== undefined ? slotData.day : 0,
    dayName: DAY_NAMES[slotData.day] || 'Week Day',
    slot: slotData.slot !== undefined ? slotData.slot : 0,
    slotTime: PERIOD_TIMES[slotData.slot] || `P${(slotData.slot || 0) + 1}`,
    batchId: slotData.batchId || STATE.studentBatch,
    subjectCode: slotData.subjectCode || 'GEN-101',
    subjectName: slotData.subjectName || getSubjectName(slotData.subjectCode),
    teacherId: slotData.teacherId || '',
    teacherName: slotData.teacherName || getTeacherName(slotData.teacherId),
    substituteTeacherId: slotData.substituteTeacherId || '',
    substituteTeacherName: slotData.substituteTeacherName || getTeacherName(slotData.substituteTeacherId),
    roomId: slotData.roomId || 'CR1',
    status: type,
    remarks: remarks || (type === 'CANCELLED' ? (slotData.cancelReason || 'Absence reported') : (type === 'SUBSTITUTED' ? (slotData.substituteNote || 'Proxy assigned') : 'Class routine action'))
  };

  STATE.classHistory.unshift(entry);
  localStorage.setItem('uniplan_class_history_v2', JSON.stringify(STATE.classHistory));

  apiCall('/api/history', 'POST', entry).catch(() => {});
}

function openClassHistoryModal() {
  renderClassHistoryView('modal-history-content-container');
  openModal('modal-class-history');
}

function renderClassHistoryView(containerId, fixedBatch = null, fixedTeacher = null) {
  const container = document.getElementById(containerId);
  if (!container) return;

  const records = STATE.classHistory || [];
  const total = records.length;
  const completed = records.filter(x => x.status === 'COMPLETED').length;
  const cancelled = records.filter(x => x.status === 'CANCELLED').length;
  const substituted = records.filter(x => x.status === 'SUBSTITUTED').length;

  container.innerHTML = `
    <!-- History KPIs -->
    <div class="history-kpi-grid">
      <div class="kpi-card">
        <div class="kpi-title">Total Logged Sessions</div>
        <div class="kpi-value" style="color:var(--slate-navy);">${total}</div>
        <div class="kpi-sub">Archived academic events</div>
      </div>
      <div class="kpi-card green-border">
        <div class="kpi-title">Conducted / Completed</div>
        <div class="kpi-value" style="color:var(--success-green);">${completed}</div>
        <div class="kpi-sub">Classes successfully held</div>
      </div>
      <div class="kpi-card red-border">
        <div class="kpi-title">Cancelled Lectures</div>
        <div class="kpi-value" style="color:var(--danger-red);">${cancelled}</div>
        <div class="kpi-sub">Faculty leave / emergencies</div>
      </div>
      <div class="kpi-card gold-border">
        <div class="kpi-title">Proxy / Substituted</div>
        <div class="kpi-value" style="color:var(--warning-amber);">${substituted}</div>
        <div class="kpi-sub">Substitute teachers engaged</div>
      </div>
    </div>

    <!-- Filters Toolbar -->
    <div class="history-toolbar">
      <input type="text" id="hist-search-${containerId}" placeholder="🔍 Search subject, topic, room..." class="form-select" style="min-width: 180px; flex:1;" oninput="applyHistoryFilter('${containerId}', '${fixedBatch || ''}', '${fixedTeacher || ''}')">
      
      <select id="hist-batch-${containerId}" class="form-select" onchange="applyHistoryFilter('${containerId}', '${fixedBatch || ''}', '${fixedTeacher || ''}')">
        <option value="ALL">All Sections / Batches</option>
        ${STATE.masters.batches.map(b => `<option value="${b.id}" ${b.id === fixedBatch ? 'selected' : ''}>${b.id}</option>`).join('')}
      </select>

      <select id="hist-status-${containerId}" class="form-select" onchange="applyHistoryFilter('${containerId}', '${fixedBatch || ''}', '${fixedTeacher || ''}')">
        <option value="ALL">All Statuses</option>
        <option value="COMPLETED">Completed Only</option>
        <option value="CANCELLED">Cancelled Only</option>
        <option value="SUBSTITUTED">Substituted Only</option>
      </select>

      <select id="hist-day-${containerId}" class="form-select" onchange="applyHistoryFilter('${containerId}', '${fixedBatch || ''}', '${fixedTeacher || ''}')">
        <option value="ALL">All Days</option>
        <option value="0">Monday</option>
        <option value="1">Tuesday</option>
        <option value="2">Wednesday</option>
        <option value="3">Thursday</option>
        <option value="4">Friday</option>
        <option value="5">Saturday</option>
      </select>

      <button type="button" class="btn-primary" style="font-size:11.5px; padding:6px 12px;" onclick="promptLogClassCompleted()">+ Log Today's Lecture</button>
      <button type="button" class="btn-gold" style="font-size:11.5px; padding:6px 12px;" onclick="exportHistoryCSV()">📥 CSV</button>
    </div>

    <div id="hist-table-target-${containerId}"></div>
  `;

  applyHistoryFilter(containerId, fixedBatch, fixedTeacher);
}

function applyHistoryFilter(containerId, fixedBatch, fixedTeacher) {
  const searchInput = document.getElementById(`hist-search-${containerId}`);
  const batchSelect = document.getElementById(`hist-batch-${containerId}`);
  const statusSelect = document.getElementById(`hist-status-${containerId}`);
  const daySelect = document.getElementById(`hist-day-${containerId}`);
  const target = document.getElementById(`hist-table-target-${containerId}`);

  if (!target) return;

  const query = (searchInput ? searchInput.value.toLowerCase().trim() : '');
  const filterBatch = (batchSelect ? batchSelect.value : 'ALL');
  const filterStatus = (statusSelect ? statusSelect.value : 'ALL');
  const filterDay = (daySelect ? daySelect.value : 'ALL');

  let filtered = STATE.classHistory || [];

  if (fixedBatch) {
    filtered = filtered.filter(x => x.batchId === fixedBatch);
  } else if (filterBatch !== 'ALL') {
    filtered = filtered.filter(x => x.batchId === filterBatch);
  }

  if (fixedTeacher) {
    filtered = filtered.filter(x => x.teacherId === fixedTeacher || x.substituteTeacherId === fixedTeacher);
  }

  if (filterStatus !== 'ALL') {
    filtered = filtered.filter(x => x.status === filterStatus);
  }

  if (filterDay !== 'ALL') {
    filtered = filtered.filter(x => String(x.day) === filterDay);
  }

  if (query) {
    filtered = filtered.filter(x =>
      x.subjectCode.toLowerCase().includes(query) ||
      x.subjectName.toLowerCase().includes(query) ||
      (x.teacherName && x.teacherName.toLowerCase().includes(query)) ||
      (x.roomId && x.roomId.toLowerCase().includes(query)) ||
      (x.remarks && x.remarks.toLowerCase().includes(query))
    );
  }

  if (filtered.length === 0) {
    target.innerHTML = `<div style="text-align:center; padding:30px; color:var(--text-muted); font-size:13px;">No historical class records match the chosen filter criteria.</div>`;
    return;
  }

  target.innerHTML = `
    <table class="avail-table">
      <thead>
        <tr>
          <th>Recorded Time</th>
          <th>Day & Slot</th>
          <th>Section</th>
          <th>Subject</th>
          <th>Faculty</th>
          <th>Venue</th>
          <th>Status</th>
          <th>Curriculum Remarks / Reason</th>
        </tr>
      </thead>
      <tbody>
        ${filtered.map(item => {
          let badgeClass = 'status-completed';
          if (item.status === 'CANCELLED') badgeClass = 'status-cancelled';
          if (item.status === 'SUBSTITUTED') badgeClass = 'status-substituted';
          if (item.status === 'SCHEDULED' || item.status === 'RESTORED') badgeClass = 'status-scheduled';

          const facultyDisplay = item.substituteTeacherName
            ? `<span style="color:#B45309; font-weight:700;">🔄 ${escapeHtml(item.substituteTeacherName)}</span> <small style="color:var(--text-muted);">(for ${escapeHtml(item.teacherName)})</small>`
            : `👨‍🏫 ${escapeHtml(item.teacherName)}`;

          return `
            <tr>
              <td style="font-family:monospace; font-size:11px; color:#475569;">${item.timestamp}</td>
              <td><strong>${item.dayName}</strong><br><small style="color:var(--text-muted);">${item.slotTime}</small></td>
              <td><span class="role-tag" style="background:#E2E8F0; color:#1E293B;">${item.batchId}</span></td>
              <td><strong>${item.subjectCode}</strong><br><small style="color:#334155;">${escapeHtml(item.subjectName)}</small></td>
              <td>${facultyDisplay}</td>
              <td><strong>${item.roomId}</strong></td>
              <td><span class="badge-history-status ${badgeClass}">${item.status}</span></td>
              <td style="font-size:11.5px; color:#334155;">${escapeHtml(item.remarks || '--')}</td>
            </tr>
          `;
        }).join('')}
      </tbody>
    </table>
  `;
}

function promptLogClassCompleted() {
  const subjectCode = prompt('Enter Subject Code (e.g. TBC301):', 'TBC301');
  if (!subjectCode) return;
  const remarks = prompt('Enter topic taught or session remarks:', 'Completed Unit 3 syllabus discussion');

  const live = getLiveClassState();
  const slotData = {
    day: live.dayIndex >= 0 && live.dayIndex < 6 ? live.dayIndex : 0,
    slot: live.slotIndex >= 0 ? live.slotIndex : 0,
    batchId: STATE.studentBatch,
    subjectCode: subjectCode.toUpperCase(),
    subjectName: getSubjectName(subjectCode),
    teacherId: STATE.teacherId,
    teacherName: getTeacherName(STATE.teacherId),
    roomId: 'CR1'
  };

  recordHistoryEvent('COMPLETED', slotData, remarks);
  showToast('success', 'Class Logged', `Lecture for ${slotData.subjectCode} added to history.`);
  refreshActiveDashboardView();
}

function exportHistoryCSV() {
  const records = STATE.classHistory || [];
  if (records.length === 0) {
    alert('No history records to export.');
    return;
  }

  let csv = 'ID,Date Time,Day,Slot,Batch,Subject Code,Subject Name,Faculty,Substitute,Room,Status,Remarks\n';
  records.forEach(r => {
    const row = [
      `"${r.id}"`,
      `"${r.timestamp}"`,
      `"${r.dayName}"`,
      `"${r.slotTime}"`,
      `"${r.batchId}"`,
      `"${r.subjectCode}"`,
      `"${r.subjectName}"`,
      `"${r.teacherName}"`,
      `"${r.substituteTeacherName || ''}"`,
      `"${r.roomId}"`,
      `"${r.status}"`,
      `"${(r.remarks || '').replace(/"/g, '""')}"`
    ];
    csv += row.join(',') + '\n';
  });

  const blob = new Blob([csv], { type: 'text/csv;charset=utf-8;' });
  const link = document.createElement('a');
  link.href = URL.createObjectURL(blob);
  link.download = `UniPlan_Class_History_${Date.now()}.csv`;
  link.click();
}

/* -------------------------------------------------------------
 * 5. CLASSROOM AVAILABILITY HUB
 * ------------------------------------------------------------- */
const CAMPUS_VENUES = [
  { id: 'CR1', type: 'Classroom 1', category: 'CR', capacity: 60, facilities: 'Projector, Smart Podium' },
  { id: 'CR2', type: 'Classroom 2', category: 'CR', capacity: 60, facilities: 'Projector, Whiteboard' },
  { id: 'CR3', type: 'Classroom 3', category: 'CR', capacity: 60, facilities: 'Smart Screen, Audio System' },
  { id: 'CR4', type: 'Classroom 4', category: 'CR', capacity: 60, facilities: 'Projector, Podium' },
  { id: 'CR5', type: 'Classroom 5', category: 'CR', capacity: 60, facilities: 'Smart Interactive Board' },
  { id: 'CR6', type: 'Classroom 6', category: 'CR', capacity: 60, facilities: 'Audio-Visual Rig' },
  { id: 'CR7', type: 'Classroom 7', category: 'CR', capacity: 60, facilities: 'Projector, Smart Podium' },
  { id: 'CR8', type: 'Classroom 8', category: 'CR', capacity: 60, facilities: 'Projector, Whiteboard' },
  { id: 'CR9', type: 'Classroom 9', category: 'CR', capacity: 60, facilities: 'Smart Screen' },
  { id: 'CR10', type: 'Classroom 10', category: 'CR', capacity: 60, facilities: 'Projector, Audio' },
  { id: 'CR11', type: 'Classroom 11', category: 'CR', capacity: 60, facilities: 'Smart Interactive Board' },
  { id: 'CR12', type: 'Classroom 12', category: 'CR', capacity: 60, facilities: 'Audio-Visual System' },
  { id: 'LT1', type: 'Lecture Theatre 1', category: 'LT', capacity: 180, facilities: 'Tiered Seating, Dual Projectors' },
  { id: 'LT2', type: 'Lecture Theatre 2', category: 'LT', capacity: 180, facilities: 'Tiered Seating, Surround Audio' },
  { id: 'LT3', type: 'Lecture Theatre 3', category: 'LT', capacity: 180, facilities: 'Tiered Seating, Recording Rig' },
  { id: 'LT4', type: 'Lecture Theatre 4', category: 'LT', capacity: 180, facilities: 'Tiered Seating, Smart Screens' },
  { id: 'Lab 1', type: 'AI & Data Science Lab', category: 'LAB', capacity: 45, facilities: 'High-Performance GPU Workstations' },
  { id: 'Lab 2', type: 'Cyber Security Lab', category: 'LAB', capacity: 45, facilities: 'Isolated Network Testbed' },
  { id: 'Lab 3', type: 'DBMS & Software Eng Lab', category: 'LAB', capacity: 45, facilities: 'Oracle & Postgres Servers' },
  { id: 'Lab 4', type: 'Data Structures Lab', category: 'LAB', capacity: 45, facilities: 'Linux Development Terminals' },
  { id: 'Lab 5', type: 'Cloud & Networks Lab', category: 'LAB', capacity: 45, facilities: 'Cisco Routers, AWS Gateway' },
  { id: 'Lab 6', type: 'IoT & Embedded Lab', category: 'LAB', capacity: 45, facilities: 'Arduino, Raspberry Pi Kits' },
  { id: 'NCR1', type: 'New Campus Room 1', category: 'NCR', capacity: 70, facilities: 'Air-Conditioned, Smart Board' },
  { id: 'NCR2', type: 'New Campus Room 2', category: 'NCR', capacity: 70, facilities: 'Air-Conditioned, Dual Screens' }
];

function openClassroomAvailabilityModal() {
  const live = getLiveClassState();
  STATE.availDay = live.dayIndex >= 0 && live.dayIndex < 6 ? live.dayIndex : 4;
  STATE.availSlot = live.slotIndex >= 0 ? live.slotIndex : 2;
  renderClassroomAvailabilityHub('modal-availability-content-container');
  openModal('modal-classroom-availability');
}

function renderClassroomAvailabilityHub(containerId) {
  const container = document.getElementById(containerId);
  if (!container) return;

  const live = getLiveClassState();
  const day = STATE.availDay !== undefined ? STATE.availDay : (live.dayIndex >= 0 && live.dayIndex < 6 ? live.dayIndex : 4);
  const slot = STATE.availSlot !== undefined ? STATE.availSlot : (live.slotIndex >= 0 ? live.slotIndex : 2);

  const venueStatuses = CAMPUS_VENUES.map(v => {
    const booked = STATE.timetableData.find(x => x.roomId === v.id && x.day === day && x.slot === slot && !x.isCancelled);
    const cancelled = STATE.timetableData.find(x => x.roomId === v.id && x.day === day && x.slot === slot && x.isCancelled);

    if (booked) {
      return {
        venue: v,
        isFree: false,
        status: 'OCCUPIED',
        booking: booked,
        reason: `Occupied: ${booked.subjectCode} (${booked.subjectName}) for Section ${booked.batchId} taken by ${booked.teacherName}`
      };
    } else if (cancelled) {
      return {
        venue: v,
        isFree: true,
        status: 'FREED_BY_CANCEL',
        cancelledSession: cancelled,
        reason: `Freed up: Lecture ${cancelled.subjectCode} was cancelled (${cancelled.cancelReason || 'Leave'}). Venue is vacant!`
      };
    } else {
      return {
        venue: v,
        isFree: true,
        status: 'FREE',
        reason: `Completely vacant and unreserved for Period ${slot + 1}. Available for class or study.`
      };
    }
  });

  const totalVenues = venueStatuses.length;
  const freeVenues = venueStatuses.filter(x => x.isFree).length;
  const occupiedVenues = totalVenues - freeVenues;
  const occupancyRate = Math.round((occupiedVenues / totalVenues) * 100);

  const freeList = venueStatuses.filter(x => x.isFree).map(x => x.venue.id);
  const quickRecHtml = freeList.length > 0
    ? `<span>🟢 <strong>${freeList.length} Venues Vacant Now:</strong> ${freeList.slice(0, 7).join(', ')}${freeList.length > 7 ? '...' : ''}</span>`
    : `<span>🔴 All venues currently reserved for this period.</span>`;

  container.innerHTML = `
    <!-- Venue Availability Toolbar -->
    <div class="venue-hub-toolbar">
      <div class="venue-hub-controls">
        <label style="font-weight:700; color:var(--slate-navy); font-size:12px;">Day:</label>
        <select id="avail-day-select-${containerId}" class="form-select" onchange="onAvailSlotChange('${containerId}')">
          <option value="0" ${day === 0 ? 'selected' : ''}>Monday</option>
          <option value="1" ${day === 1 ? 'selected' : ''}>Tuesday</option>
          <option value="2" ${day === 2 ? 'selected' : ''}>Wednesday</option>
          <option value="3" ${day === 3 ? 'selected' : ''}>Thursday</option>
          <option value="4" ${day === 4 ? 'selected' : ''}>Friday</option>
          <option value="5" ${day === 5 ? 'selected' : ''}>Saturday</option>
        </select>

        <label style="font-weight:700; color:var(--slate-navy); font-size:12px;">Period:</label>
        <select id="avail-slot-select-${containerId}" class="form-select" onchange="onAvailSlotChange('${containerId}')">
          ${PERIOD_TIMES.map((t, idx) => `<option value="${idx}" ${slot === idx ? 'selected' : ''}>P${idx + 1} (${t})</option>`).join('')}
        </select>

        <button type="button" class="btn-primary" style="font-size:11.5px; padding:6px 12px;" onclick="jumpToCurrentPeriod('${containerId}')">⚡ Right Now</button>
      </div>

      <div class="venue-hub-controls">
        <input type="text" id="avail-search-${containerId}" placeholder="Search room code (e.g. CR1, LT3)..." class="form-select" style="min-width: 170px;" oninput="filterVenueCards('${containerId}')">
        
        <select id="avail-cat-${containerId}" class="form-select" onchange="filterVenueCards('${containerId}')">
          <option value="ALL">All Categories</option>
          <option value="CR">Classrooms (CR)</option>
          <option value="LT">Lecture Theatres (LT)</option>
          <option value="LAB">Specialized Labs</option>
          <option value="NCR">New Campus (NCR)</option>
        </select>

        <select id="avail-stat-${containerId}" class="form-select" onchange="filterVenueCards('${containerId}')">
          <option value="ALL">All Statuses</option>
          <option value="FREE">Available / Vacant Only</option>
          <option value="OCCUPIED">Occupied Only</option>
        </select>
      </div>
    </div>

    <!-- Quick Recommendation Banner -->
    <div class="venue-quick-recommend">
      ${quickRecHtml}
      <span style="font-size:11.5px; color:#1E40AF; font-weight:600;">Period ${slot + 1} (${PERIOD_TIMES[slot]}) on ${DAY_NAMES[day]}</span>
    </div>

    <!-- Venue Availability KPIs -->
    <div class="history-kpi-grid">
      <div class="kpi-card">
        <div class="kpi-title">Total Campus Venues</div>
        <div class="kpi-value" style="color:var(--slate-navy);">${totalVenues}</div>
        <div class="kpi-sub">Across 4 university zones</div>
      </div>
      <div class="kpi-card green-border">
        <div class="kpi-title">Available / Vacant</div>
        <div class="kpi-value" style="color:var(--success-green);">${freeVenues}</div>
        <div class="kpi-sub">Free for booking or extra lecture</div>
      </div>
      <div class="kpi-card red-border">
        <div class="kpi-title">In Session / Occupied</div>
        <div class="kpi-value" style="color:var(--danger-red);">${occupiedVenues}</div>
        <div class="kpi-sub">Conducting scheduled classes</div>
      </div>
      <div class="kpi-card gold-border">
        <div class="kpi-title">Campus Occupancy</div>
        <div class="kpi-value" style="color:var(--warning-amber);">${occupancyRate}%</div>
        <div class="kpi-sub">Space utilization rate</div>
      </div>
    </div>

    <!-- Venue Cards Grid Target -->
    <div id="venue-cards-target-${containerId}" class="venue-cards-grid"></div>
  `;

  renderVenueCards(containerId, venueStatuses);
}

function onAvailSlotChange(containerId) {
  const dEl = document.getElementById(`avail-day-select-${containerId}`);
  const sEl = document.getElementById(`avail-slot-select-${containerId}`);
  if (dEl && sEl) {
    STATE.availDay = parseInt(dEl.value, 10);
    STATE.availSlot = parseInt(sEl.value, 10);
    renderClassroomAvailabilityHub(containerId);
  }
}

function jumpToCurrentPeriod(containerId) {
  const live = getLiveClassState();
  STATE.availDay = live.dayIndex >= 0 && live.dayIndex < 6 ? live.dayIndex : 4;
  STATE.availSlot = live.slotIndex >= 0 ? live.slotIndex : 2;
  renderClassroomAvailabilityHub(containerId);
  showToast('upcoming', 'Current Period Loaded', `Showing availability for ${DAY_NAMES[STATE.availDay]} Period ${STATE.availSlot + 1}`);
}

function renderVenueCards(containerId, list) {
  const target = document.getElementById(`venue-cards-target-${containerId}`);
  if (!target) return;

  const searchEl = document.getElementById(`avail-search-${containerId}`);
  const catEl = document.getElementById(`avail-cat-${containerId}`);
  const statEl = document.getElementById(`avail-stat-${containerId}`);

  const query = searchEl ? searchEl.value.toLowerCase().trim() : '';
  const filterCat = catEl ? catEl.value : 'ALL';
  const filterStat = statEl ? statEl.value : 'ALL';

  let filtered = list;

  if (filterCat !== 'ALL') {
    filtered = filtered.filter(x => x.venue.category === filterCat);
  }

  if (filterStat === 'FREE') {
    filtered = filtered.filter(x => x.isFree);
  } else if (filterStat === 'OCCUPIED') {
    filtered = filtered.filter(x => !x.isFree);
  }

  if (query) {
    filtered = filtered.filter(x =>
      x.venue.id.toLowerCase().includes(query) ||
      x.venue.type.toLowerCase().includes(query) ||
      (x.booking && x.booking.subjectCode.toLowerCase().includes(query)) ||
      (x.booking && x.booking.batchId.toLowerCase().includes(query))
    );
  }

  if (filtered.length === 0) {
    target.innerHTML = `<div style="grid-column: 1 / -1; text-align:center; padding:30px; color:var(--text-muted); font-size:13px;">No classrooms match the selected filter criteria.</div>`;
    return;
  }

  target.innerHTML = filtered.map(item => {
    const v = item.venue;
    let cardClass = 'venue-status-card';
    let pillClass = 'pill-free';
    let pillText = 'AVAILABLE';
    let bodyText = `<div style="color:var(--success-green); font-weight:600; margin-bottom:4px;">🟢 Vacant & Free for Use</div><div style="font-size:11.5px; color:var(--text-muted);">${item.reason}</div>`;

    if (item.status === 'OCCUPIED') {
      cardClass += ' occupied';
      pillClass = 'pill-occupied';
      pillText = 'OCCUPIED';
      bodyText = `
        <div style="font-weight:700; color:#BE123C; margin-bottom:2px;">🔴 Class In Session:</div>
        <div style="font-size:12.5px; font-weight:700; color:var(--slate-navy);">${item.booking.subjectCode} — ${escapeHtml(item.booking.subjectName)}</div>
        <div style="font-size:11.5px; color:#475569; margin-top:2px;">Section: <strong>${item.booking.batchId}</strong> • Faculty: <strong>${escapeHtml(item.booking.teacherName)}</strong></div>
      `;
    } else if (item.status === 'FREED_BY_CANCEL') {
      cardClass += ' freed-cancel';
      pillClass = 'pill-freed';
      pillText = 'FREED (CANCELLED)';
      bodyText = `
        <div style="font-weight:700; color:#B45309; margin-bottom:2px;">🟡 Freed via Cancellation:</div>
        <div style="font-size:12px; color:#78350F;">${escapeHtml(item.reason)}</div>
      `;
    }

    return `
      <div class="${cardClass}">
        <div>
          <div class="venue-card-top">
            <div>
              <div class="venue-card-id">${v.id}</div>
              <div class="venue-card-type">${v.type}</div>
            </div>
            <span class="venue-card-status-pill ${pillClass}">${pillText}</span>
          </div>
          <div class="venue-card-body">${bodyText}</div>
        </div>
        <div>
          <div class="venue-card-meta" style="margin-bottom:10px;">
            Capacity: <strong>${v.capacity}</strong> • ${v.facilities}
          </div>
          <button type="button" class="btn-slot-tiny" style="width:100%; text-align:center; padding:5px 8px;" onclick="openVenueScheduleModal('${v.id}')">
            📅 View Full Venue Routine
          </button>
        </div>
      </div>
    `;
  }).join('');
}

function filterVenueCards(containerId) {
  onAvailSlotChange(containerId);
}

function openVenueScheduleModal(roomId) {
  const modal = document.getElementById('modal-venue-schedule');
  const title = document.getElementById('venue-schedule-modal-title');
  const content = document.getElementById('venue-schedule-modal-content');
  if (!modal || !content) return;

  const venue = CAMPUS_VENUES.find(x => x.id === roomId) || { id: roomId, type: 'Classroom', capacity: 60, facilities: 'Standard facilities' };
  title.textContent = `Weekly Routine & Timetable: ${venue.id} (${venue.type})`;

  const venueSessions = STATE.timetableData.filter(x => x.roomId === roomId);

  let html = `
    <div style="background:#F8FAFC; border:1px solid #E2E8F0; border-radius:6px; padding:12px; margin-bottom:14px; font-size:12px;">
      Venue: <strong>${venue.id}</strong> • Category: <strong>${venue.type}</strong> • Capacity: <strong>${venue.capacity} seats</strong> • Status: <strong>Clash-free</strong>
    </div>
    <table class="avail-table">
      <thead>
        <tr>
          <th style="width: 110px;">Period</th>
          <th>Monday</th>
          <th>Tuesday</th>
          <th>Wednesday</th>
          <th>Thursday</th>
          <th>Friday</th>
          <th>Saturday</th>
        </tr>
      </thead>
      <tbody>
  `;

  for (let s = 0; s < PERIOD_TIMES.length; s++) {
    html += `<tr><td class="time-slot-label"><strong>P${s + 1}</strong><br><small>${PERIOD_TIMES[s]}</small></td>`;
    for (let d = 0; d < 6; d++) {
      const match = venueSessions.find(x => x.day === d && x.slot === s);
      if (match) {
        if (match.isCancelled) {
          html += `<td><span class="badge-history-status status-cancelled">Cancelled</span><br><small style="color:#BE123C;">${match.subjectCode}</small></td>`;
        } else {
          html += `<td style="background:#FFF1F2; border-left:3px solid #BE123C;"><strong>${match.subjectCode}</strong><br><small>${match.batchId}</small><br><span style="font-size:10px; color:var(--text-muted);">${match.teacherName}</span></td>`;
        }
      } else {
        html += `<td style="background:#F0FDF4; color:#15803D; font-size:11px;">🟢 FREE</td>`;
      }
    }
    html += `</tr>`;
  }

  html += `</tbody></table>`;
  content.innerHTML = html;
  openModal('modal-venue-schedule');
}

/* -------------------------------------------------------------
 * 6. HELPER LOOKUPS
 * ------------------------------------------------------------- */
function getRoomType(roomId) {
  const r = CAMPUS_VENUES.find(x => x.id === roomId) || (STATE.masters.rooms && STATE.masters.rooms.find(x => x.id === roomId));
  return r ? r.type : 'Classroom';
}

function getSubjectName(code) {
  const s = STATE.masters.subjects && STATE.masters.subjects.find(x => x.code === code);
  return s ? s.name : code;
}

function getTeacherName(id) {
  const t = STATE.masters.teachers && STATE.masters.teachers.find(x => x.id === id);
  return t ? t.name : id;
}


/* =============================================================
   ROLE PERMISSIONS & LOCK INDICATOR CONTROLLER
   ============================================================= */
function updateNavLockIndicators() {
  const lockTeacher = document.getElementById('lock-teacher');
  const lockAdmin = document.getElementById('lock-admin');
  const btnTeacher = document.getElementById('btn-tab-teacher');
  const btnAdmin = document.getElementById('btn-tab-admin');

  const onStudentPortal = STATE.currentDashboard === 'student';
  const isTeacherOrAdmin = !onStudentPortal && STATE.user && (STATE.user.role === 'TEACHER' || STATE.user.role === 'ADMIN');
  const isAdmin = !onStudentPortal && STATE.user && STATE.user.role === 'ADMIN';

  if (lockTeacher) {
    if (isTeacherOrAdmin) {
      lockTeacher.classList.add('unlocked');
      if (btnTeacher) btnTeacher.classList.remove('nav-locked');
      if (btnTeacher) btnTeacher.title = 'Teacher Dashboard';
    } else {
      lockTeacher.classList.remove('unlocked');
      if (btnTeacher) btnTeacher.classList.add('nav-locked');
      if (btnTeacher) btnTeacher.title = 'Faculty Login Required — Protected Dashboard';
    }
  }

  if (lockAdmin) {
    if (isAdmin) {
      lockAdmin.classList.add('unlocked');
      if (btnAdmin) btnAdmin.classList.remove('nav-locked');
      if (btnAdmin) btnAdmin.title = 'Admin Dashboard';
    } else {
      lockAdmin.classList.remove('unlocked');
      if (btnAdmin) btnAdmin.classList.add('nav-locked');
      if (btnAdmin) btnAdmin.title = 'Administrator Login Required — Protected Dashboard';
    }
  }
}

function showAccessDeniedModal(targetRole, fromStudentPortal = false) {
  const titleEl = document.getElementById('denied-modal-title');
  const msgEl = document.getElementById('denied-modal-msg');
  const loginBtn = document.getElementById('btn-denied-login-action');

  if (targetRole === 'teacher') {
    if (titleEl) titleEl.textContent = fromStudentPortal ? 'Faculty Re-Authentication Required' : 'Faculty Portal Protected';
    if (msgEl) {
      if (fromStudentPortal) {
        msgEl.innerHTML = `You are currently on the <strong>Student Portal</strong>. For security, switching into the <strong>Teacher Dashboard</strong> always requires signing in again with Faculty credentials.`;
      } else {
        const currentRoleText = STATE.user ? `signed in as a ${STATE.user.role}` : 'an unauthenticated student / guest';
        msgEl.innerHTML = `You are currently <strong>${currentRoleText}</strong>. Students and unauthorized visitors <strong>cannot directly switch to the Teacher Dashboard</strong>.<br><br>The Teacher Dashboard requires authorized Faculty credentials to inspect assigned teaching routines, manage attendance, submit cancellations, and assign substitute instructors.`;
      }
    }
    if (loginBtn) {
      loginBtn.innerHTML = fromStudentPortal ? '🔑 Sign In Again as Teacher' : '🔑 Sign In as Teacher';
      loginBtn.onclick = () => goToRoleLogin('teacher');
    }
  } else if (targetRole === 'admin') {
    if (titleEl) titleEl.textContent = fromStudentPortal ? 'Admin Re-Authentication Required' : 'Administrator Portal Protected';
    if (msgEl) {
      msgEl.innerHTML = fromStudentPortal
        ? `You are currently on the <strong>Student Portal</strong>. For security, switching into the <strong>Admin Dashboard</strong> requires signing in again with Administrative credentials.`
        : `Administrative credentials are required to access Master Academic Timetables, the Auto-Scheduler engine, user accounts, and cybersecurity audit logs.`;
    }
    if (loginBtn) {
      loginBtn.innerHTML = fromStudentPortal ? '🛡️ Sign In Again as Admin' : '🛡️ Sign In as Admin';
      loginBtn.onclick = () => goToRoleLogin('admin');
    }
  }

  openModal('modal-access-denied');
}

function goToRoleLogin(role) {
  closeModal('modal-access-denied');
  STATE.token = null;
  STATE.user = null;
  localStorage.removeItem('uniplan_token');
  renderUserAuthStatus();
  updateNavLockIndicators();
  selectLoginRole(role);
  switchDashboard('login', true);
  const pInput = document.getElementById('auth-password');
  if (pInput) pInput.focus();
}

function continueAsGuestStudent() {
  STATE.user = {
    id: 'GUEST-STU',
    username: 'guest_student',
    name: 'Guest Student',
    role: 'STUDENT',
    batchId: 'BCA-3-G1',
    isGuest: true
  };
  renderUserAuthStatus();
  updateNavLockIndicators();
  switchDashboard('student', true);
  showToast('info', 'Guest Student Portal', 'Viewing Section BCA-3-G1 routine. Teacher and Admin dashboards are protected.');
}

function quickLoginAs(role) {
  selectLoginRole(role);
  const uInput = document.getElementById('auth-username');
  const pInput = document.getElementById('auth-password');
  const cDisp = document.getElementById('captcha-display');
  const cInput = document.getElementById('auth-captcha');
  if (role === 'teacher') {
    if (uInput) uInput.value = 'teacher1';
    if (pInput) pInput.value = 'teacher123';
  } else if (role === 'admin') {
    if (uInput) uInput.value = 'admin';
    if (pInput) pInput.value = 'admin123';
  } else {
    if (uInput) uInput.value = 'student1';
    if (pInput) pInput.value = 'student123';
  }
  if (cDisp && cInput) cInput.value = cDisp.textContent.trim();
  handleAuthSubmit(new Event('submit'));
}

/* =============================================================
   AUTONOMOUS TIMETABLE GENERATOR ENGINE (CSP SOLVER)
   ============================================================= */
let autogenScope = 'all';
let autogenDensity = 'standard';

function openAutoGenerateModal() {
  if (!STATE.user || STATE.user.role !== 'ADMIN') {
    showAccessDeniedModal('admin');
    return;
  }

  autogenScope = 'all';
  autogenDensity = 'standard';

  const tileAll = document.getElementById('tile-scope-all');
  const tileBatch = document.getElementById('tile-scope-batch');
  if (tileAll && tileBatch) {
    tileAll.classList.add('selected');
    tileBatch.classList.remove('selected');
  }

  const batchDesc = document.getElementById('autogen-batch-desc');
  if (batchDesc) {
    batchDesc.textContent = `Schedules section ${STATE.adminBatch || 'BCA-3-G1'} with zero clashes against existing sessions.`;
  }

  const tileStd = document.getElementById('tile-density-std');
  const tileInt = document.getElementById('tile-density-int');
  if (tileStd && tileInt) {
    tileStd.classList.add('selected');
    tileInt.classList.remove('selected');
  }

  const progBox = document.getElementById('autogen-progress-box');
  const resBox = document.getElementById('autogen-results-box');
  if (progBox) progBox.style.display = 'none';
  if (resBox) resBox.style.display = 'none';

  openModal('modal-autogen');
}

function selectAutogenScope(scope) {
  autogenScope = scope;
  const tileAll = document.getElementById('tile-scope-all');
  const tileBatch = document.getElementById('tile-scope-batch');
  if (tileAll && tileBatch) {
    if (scope === 'all') {
      tileAll.classList.add('selected');
      tileBatch.classList.remove('selected');
    } else {
      tileBatch.classList.add('selected');
      tileAll.classList.remove('selected');
    }
  }
}

function selectAutogenDensity(density) {
  autogenDensity = density;
  const tileStd = document.getElementById('tile-density-std');
  const tileInt = document.getElementById('tile-density-int');
  if (tileStd && tileInt) {
    if (density === 'standard') {
      tileStd.classList.add('selected');
      tileInt.classList.remove('selected');
    } else {
      tileInt.classList.add('selected');
      tileStd.classList.remove('selected');
    }
  }
}

function runAutonomousTimetableGenerator(options = {}) {
  const scope = options.scope || 'all';
  const targetBatchId = options.batchId || STATE.adminBatch || 'BCA-3-G1';
  const density = options.density || 'standard';
  const lunchSlot = 4; // Period 5 (12:00 - 12:55 PM) is reserved for Lunch / Recess
  const availableSlots = [0, 1, 2, 3, 5, 6, 7, 8, 9]; // 9 available slots, preserving lunch

  const rooms = (STATE.masters.rooms && STATE.masters.rooms.length > 0) ? STATE.masters.rooms : [
    { id: 'CR1', type: 'Classroom 1' },
    { id: 'CR2', type: 'Classroom 2' },
    { id: 'CR3', type: 'Classroom 3' },
    { id: 'CR4', type: 'Classroom 4' },
    { id: 'CR5', type: 'Classroom 5' },
    { id: 'CR6', type: 'Classroom 6' },
    { id: 'CR7', type: 'Classroom 7' },
    { id: 'CR8', type: 'Classroom 8' },
    { id: 'LT1', type: 'Lecture Theatre 1' },
    { id: 'LT2', type: 'Lecture Theatre 2' },
    { id: 'LT3', type: 'Lecture Theatre 3' },
    { id: 'LT4', type: 'Lecture Theatre 4' },
    { id: 'Lab-1', type: 'Lab (Data Science & AI)' },
    { id: 'Lab-2', type: 'Lab (Database Systems)' },
    { id: 'Lab-3', type: 'Lab (Operating Systems)' },
    { id: 'Lab-4', type: 'Lab (Programming & Networks)' },
    { id: 'NCR1', type: 'New Campus Room 1' },
    { id: 'NCR2', type: 'New Campus Room 2' },
    { id: 'NCR3', type: 'New Campus Room 3' },
    { id: 'NCR4', type: 'New Campus Room 4' }
  ];

  const labRooms = rooms.filter(r => r.id.toLowerCase().includes('lab') || (r.type && r.type.toLowerCase().includes('lab')));
  const theoryRooms = rooms.filter(r => !labRooms.some(lr => lr.id === r.id));

  const teachers = (STATE.masters.teachers && STATE.masters.teachers.length > 0) ? STATE.masters.teachers : [
    { id: 'T01', name: 'Dr. Pramod Mehra' },
    { id: 'T02', name: 'Dr. K. C. Purohit' },
    { id: 'T03', name: 'Dr. Amit Kumar' },
    { id: 'T04', name: 'Dr. D. C. Dobhal' },
    { id: 'T05', name: 'Mr. Yogesh' },
    { id: 'T06', name: 'Mr. J. Bhatt' },
    { id: 'T07', name: 'Dr. Varsha Mittal' },
    { id: 'T08', name: 'Mr. Saurabh Rawat' }
  ];

  let batchesToSchedule = [];
  if (scope === 'all') {
    batchesToSchedule = (STATE.masters.batches && STATE.masters.batches.length > 0)
      ? [...STATE.masters.batches]
      : [{ id: 'BCA-3-G1', name: 'BCA III Sec G1 (CR1)' }];
  } else {
    const bObj = (STATE.masters.batches || []).find(b => b.id === targetBatchId) || { id: targetBatchId, name: targetBatchId };
    batchesToSchedule = [bObj];
  }

  // 3-Dimensional Occupancy Tracking (Day x Slot)
  const roomBusy = {};
  const teacherBusy = {};
  const batchBusy = {};
  const teacherWorkload = {};

  teachers.forEach(t => { teacherWorkload[t.id] = 0; });

  for (let d = 0; d < 6; d++) {
    roomBusy[d] = {};
    teacherBusy[d] = {};
    batchBusy[d] = {};
    for (let s = 0; s < 10; s++) {
      roomBusy[d][s] = new Set();
      teacherBusy[d][s] = new Set();
      batchBusy[d][s] = new Set();
    }
  }

  let finalSchedule = [];

  // If single batch scope, keep existing sessions for other batches and mark their occupied slots
  if (scope === 'batch' && Array.isArray(STATE.timetableData)) {
    STATE.timetableData.forEach(sess => {
      if (sess.batchId !== targetBatchId) {
        finalSchedule.push({ ...sess });
        const d = sess.day;
        const s = sess.slot;
        if (d >= 0 && d < 6 && s >= 0 && s < 10) {
          if (sess.roomId) roomBusy[d][s].add(sess.roomId);
          if (sess.teacherId) {
            teacherBusy[d][s].add(sess.teacherId);
            teacherWorkload[sess.teacherId] = (teacherWorkload[sess.teacherId] || 0) + 1;
          }
          if (sess.batchId) batchBusy[d][s].add(sess.batchId);
        }
      }
    });
  }

  function getCurriculumForBatch(batchId) {
    if (batchId.startsWith('BCA-3') || batchId.includes('CYBER')) {
      return [
        { code: 'TBC301', name: 'Introduction to Data Structures', isLab: false, hours: density === 'intensive' ? 5 : 4 },
        { code: 'TBC302', name: 'Introduction to Database Management System', isLab: false, hours: density === 'intensive' ? 5 : 4 },
        { code: 'TBC303', name: 'Digital Logic Design', isLab: false, hours: density === 'intensive' ? 4 : 4 },
        { code: 'TBC304', name: 'Skills for Career Success - I', isLab: false, hours: 3 },
        { code: 'TBC311', name: 'Foundations of Artificial Intelligence', isLab: false, hours: 3 },
        { code: 'TBC313', name: 'Fundamentals of Cloud Computing', isLab: false, hours: 3 },
        { code: 'PBC301', name: 'Introduction to Data Structures Lab', isLab: true, hours: 2 },
        { code: 'PBC302', name: 'Database Management System Lab', isLab: true, hours: 2 }
      ];
    } else if (batchId.startsWith('BCA-1')) {
      return [
        { code: 'BMC101', name: 'Introduction to Operating Systems', isLab: false, hours: density === 'intensive' ? 5 : 4 },
        { code: 'TBD102', name: 'Fundamentals of Python Programming', isLab: false, hours: density === 'intensive' ? 5 : 4 },
        { code: 'BBC111', name: 'Basic Mathematics - I', isLab: false, hours: density === 'intensive' ? 4 : 4 },
        { code: 'CAD101', name: 'Probability and Statistics', isLab: false, hours: 4 },
        { code: 'GEN-EL', name: 'Generic Elective & Professional Ethics', isLab: false, hours: 3 },
        { code: 'PBC101', name: 'Digital Productivity Tools Laboratory', isLab: true, hours: 2 },
        { code: 'PBC102', name: 'Computer Programming Laboratory', isLab: true, hours: 2 }
      ];
    } else if (batchId.startsWith('MCA-1')) {
      return [
        { code: 'BMC301', name: 'Introduction to Object-Oriented Programming', isLab: false, hours: density === 'intensive' ? 5 : 4 },
        { code: 'BMD102', name: 'Introduction to DBMS', isLab: false, hours: density === 'intensive' ? 5 : 4 },
        { code: 'BMD103', name: 'Introduction to Operating Systems', isLab: false, hours: 4 },
        { code: 'CAM101', name: 'Probability and Statistics', isLab: false, hours: 4 },
        { code: 'TBC313', name: 'Fundamentals of Cloud Computing', isLab: false, hours: 3 },
        { code: 'PBC301', name: 'Advanced Data Structures Lab', isLab: true, hours: 2 },
        { code: 'PBC302', name: 'Database Management System Lab', isLab: true, hours: 2 }
      ];
    } else {
      return [
        { code: 'CAD301', name: 'Foundations of Artificial Intelligence', isLab: false, hours: density === 'intensive' ? 5 : 4 },
        { code: 'BMC301', name: 'Object-Oriented Software Design', isLab: false, hours: density === 'intensive' ? 5 : 4 },
        { code: 'TBC313', name: 'Fundamentals of Cloud Computing', isLab: false, hours: 4 },
        { code: 'GEN-EL', name: 'Startup Financing & Generic Elective', isLab: false, hours: 3 },
        { code: 'MCP301', name: 'Mini Project / Research Seminar', isLab: false, hours: 3 },
        { code: 'MDP301', name: 'Mini Project Lab / Research Workshop', isLab: true, hours: 2 }
      ];
    }
  }

  // Assign teachers by subject domain
  const subjectFacultyCache = {};
  function getTeacherForSubject(subjCode, bIdx) {
    if (!subjectFacultyCache[subjCode]) {
      const sortedTeachers = [...teachers].sort((a, b) => (teacherWorkload[a.id] || 0) - (teacherWorkload[b.id] || 0));
      const pickIdx = bIdx % Math.min(sortedTeachers.length, 6);
      subjectFacultyCache[subjCode] = sortedTeachers[pickIdx];
    }
    return subjectFacultyCache[subjCode] || teachers[0];
  }

  // Home room assignment
  const batchHomeRooms = {};
  batchesToSchedule.forEach((b, idx) => {
    const match = b.name ? b.name.match(/\((CR\d+|LT\d+|NCR\d+)\)/) : null;
    if (match) {
      batchHomeRooms[b.id] = match[1];
    } else {
      batchHomeRooms[b.id] = theoryRooms[idx % theoryRooms.length].id;
    }
  });

  let totalSessionsPlaced = 0;
  let batchesCount = 0;

  batchesToSchedule.forEach((batch, bIdx) => {
    const curriculum = getCurriculumForBatch(batch.id);
    const dailySubjectCount = {};

    curriculum.forEach(subj => {
      let assignedTeacher = getTeacherForSubject(subj.code, bIdx);
      const targetHours = subj.hours || 3;
      let scheduledHours = 0;

      const candidateRooms = subj.isLab
        ? (labRooms.length > 0 ? labRooms : rooms)
        : [
            rooms.find(r => r.id === batchHomeRooms[batch.id]) || theoryRooms[bIdx % theoryRooms.length],
            ...theoryRooms
          ].filter(Boolean);

      for (let attempt = 0; attempt < 3 && scheduledHours < targetHours; attempt++) {
        for (let d = 0; d < 6 && scheduledHours < targetHours; d++) {
          const daySubjKey = `${d}_${subj.code}`;
          if ((dailySubjectCount[daySubjKey] || 0) >= (subj.isLab ? 2 : 1)) {
            continue; // Balanced spread: no duplicate theory on same day
          }

          for (let s of availableSlots) {
            if (scheduledHours >= targetHours) break;
            if (batchBusy[d][s].has(batch.id)) continue;

            let currentTeacher = assignedTeacher;
            if (teacherBusy[d][s].has(currentTeacher.id)) {
              const altTeacher = teachers.find(t =>
                !teacherBusy[d][s].has(t.id) &&
                (teacherWorkload[t.id] || 0) < 22
              );
              if (altTeacher) {
                currentTeacher = altTeacher;
              } else {
                continue;
              }
            }

            let bookedRoom = null;
            for (let r of candidateRooms) {
              if (!roomBusy[d][s].has(r.id)) {
                bookedRoom = r;
                break;
              }
            }
            if (!bookedRoom) continue;

            // Place Session with 0 clashes!
            roomBusy[d][s].add(bookedRoom.id);
            teacherBusy[d][s].add(currentTeacher.id);
            batchBusy[d][s].add(batch.id);
            teacherWorkload[currentTeacher.id] = (teacherWorkload[currentTeacher.id] || 0) + 1;
            dailySubjectCount[daySubjKey] = (dailySubjectCount[daySubjKey] || 0) + 1;
            scheduledHours++;
            totalSessionsPlaced++;

            finalSchedule.push({
              id: `AUTO-${batch.id}-${d}-${s}-${Math.random().toString(36).substr(2, 6).toUpperCase()}`,
              day: d,
              slot: s,
              batchId: batch.id,
              subjectCode: subj.code,
              subjectName: subj.name,
              teacherId: currentTeacher.id,
              teacherName: currentTeacher.name,
              roomId: bookedRoom.id,
              roomType: bookedRoom.type || (subj.isLab ? 'Lab' : 'Classroom'),
              isCancelled: 0,
              substituteTeacherId: null,
              substituteTeacherName: null,
              cancelReason: null,
              substituteNote: null
            });
          }
        }
      }
    });
    batchesCount++;
  });

  return {
    success: true,
    totalSessions: totalSessionsPlaced,
    batchesScheduled: batchesCount,
    data: finalSchedule
  };
}

async function executeAutonomousTimetableGeneration() {
  const progBox = document.getElementById('autogen-progress-box');
  const resBox = document.getElementById('autogen-results-box');
  const progText = document.getElementById('autogen-progress-text');
  const btn = document.getElementById('btn-run-autogen');

  if (progBox) progBox.style.display = 'block';
  if (resBox) resBox.style.display = 'none';
  if (btn) btn.disabled = true;

  if (progText) progText.textContent = `⚡ Scheduling ${autogenScope === 'all' ? 'All University Batches' : STATE.adminBatch}...`;

  setTimeout(async () => {
    const result = runAutonomousTimetableGenerator({
      scope: autogenScope,
      batchId: STATE.adminBatch || 'BCA-3-G1',
      density: autogenDensity
    });

    STATE.timetableData = result.data;
    try {
      localStorage.setItem('uniplan_timetable_custom', JSON.stringify(result.data));
    } catch (e) {}

    // Persist to backend if API online
    try {
      await apiCall('/api/timetable/autogen', 'POST', {
        scope: autogenScope,
        batchId: STATE.adminBatch || 'BCA-3-G1',
        density: autogenDensity,
        sessions: result.data
      });
    } catch (e) {}

    refreshActiveDashboardView();

    if (progBox) progBox.style.display = 'none';
    if (resBox) resBox.style.display = 'block';
    if (btn) btn.disabled = false;

    const resSessions = document.getElementById('res-total-sessions');
    const resBatches = document.getElementById('res-batches-count');
    const resClashes = document.getElementById('res-clashes-count');

    if (resSessions) resSessions.textContent = result.totalSessions;
    if (resBatches) resBatches.textContent = result.batchesScheduled;
    if (resClashes) resClashes.textContent = '0 (Zero Clashes)';

    showToast('success', 'Autonomous Timetable Generated', `Created ${result.totalSessions} conflict-free sessions across ${result.batchesScheduled} batches with 0 clashes!`);
  }, 400);
}

// Redirect legacy triggerAutoScheduler to the new autonomous modal
async function triggerAutoScheduler() {
  openAutoGenerateModal();
}

