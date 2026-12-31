
static void vpDown(int pointerId, int pointerTypeMouse, int button, double clientX, double clientY) {
  if (!haveCar || (pointerTypeMouse && button != 0)) return;
  if (ignitionConsumedTap) { ignitionConsumedTap = 0; return; }
  warmAllDials = 1;
  clusterTouch = 1;
  renderHUD();
  if (mode == M_GPS) startGpsLoop();
  dragging = 1;
  dragMoved = 0;
  dragPointerId = pointerId;
  dragOrigin = verticalMode() ? clientY : clientX;
  dragLastPos = dragOrigin;
  dragLastT = rm_now();
  dragVel = 0;
  clearHoldTimer();
  double vis = isPhonePortrait() ? triVisualStart() : visualStart();
  endReturn();
  rm_class(trackEl, "no-anim", 1);
  dragStartWin = js_round(vis * 1000) / 1000;
  if (isPhonePortrait()) triApply(dragStartWin);
  else {
    rm_set_style(trackEl, "--win-start", numstr(dragStartWin));
    rm_set_style(trackEl, "--drag", "0px");
  }
  rm_capture(viewportEl, pointerId, 0);
  rm_class(viewportEl, "dragging", 1);
}
static int vpMove(int pointerId, double clientX, double clientY, double now) {
  if (!dragging || pointerId != dragPointerId) return 0;
  double pos = verticalMode() ? clientY : clientX;
  double dx = pos - dragOrigin;
  if (fabs(dx) > 4) dragMoved = 1;
  if (now > dragLastT) dragVel = (pos - dragLastPos) / (now - dragLastT);
  dragLastPos = pos;
  dragLastT = now;
  double size = slotSize(); if (!size) size = 1;
  int maxS = maxStartFor(&currentCar);
  double projected = dragStartWin - dx / size;
  double off = dx;
  if (projected < 0) off = dragStartWin * size + (dx - dragStartWin * size) * 0.35;
  else if (projected > maxS) off = -(maxS - dragStartWin) * size + (dx + (maxS - dragStartWin) * size) * 0.35;
  if (isPhonePortrait()) triApply(dragStartWin - off / size);
  else {
    rm_set_style(trackEl, "--win-start", numstr(dragStartWin));
    char t[64]; snprintf(t, sizeof t, "%spx", fixedstr(off, 1));
    rm_set_style(trackEl, "--drag", t);
  }
  return 1;
}
static void endDrag(int hasEvent, int pointerId, double clientX, double clientY, int cancelled) {
  if (!dragging || (hasEvent && pointerId != dragPointerId)) return;
  dragging = 0;
  clusterTouch = 0;
  warmAllDials = 0;
  rm_class(viewportEl, "dragging", 0);
  double pos = hasEvent ? (verticalMode() ? clientY : clientX) : dragLastPos;
  double dx = pos - dragOrigin;
  double size = slotSize(); if (!size) size = 1;
  int maxS = maxStartFor(&currentCar);
  double target = dragStartWin;
  if (!cancelled && dragMoved) {
    double shift = -dx / size;
    if (fabs(shift) < 0.5 && fabs(dragVel) > 0.45 && fabs(dx) > 18) shift = dragVel < 0 ? 1 : -1;
    target = js_round(dragStartWin + shift);
  }
  if (target < 0) target = 0;
  if (target > maxS) target = maxS;
  rm_class(trackEl, "no-anim", 0);
  if (isPhonePortrait()) triApply(target);
  else {
    rm_set_style(trackEl, "--drag", "0px");
    rm_set_style(trackEl, "--win-start", numstr(target));
  }
  if (dragMoved && !cancelled) {
    heldStartNull = 0; heldStart = target;
    scheduleRecenter();
  } else if (!heldStartNull) {
    double hs = js_round(dragStartWin) < 0 ? 0 : fmin(js_round(dragStartWin), maxS);
    heldStart = hs;
    target = hs;
    if (isPhonePortrait()) triApply(target); else rm_set_style(trackEl, "--win-start", numstr(target));
    scheduleRecenter();
  }
  dragMoved = 0;
  renderHUD();
}
static double wheelAccum = 0;
static double wheelLockUntil = 0;
static int onWheel(double deltaX, double deltaY) {
  if (!haveCar) return 0;
  double d = fabs(deltaX) > fabs(deltaY) ? deltaX : deltaY;
  double now = rm_now();
  if (now < wheelLockUntil) return 1;
  wheelAccum += d;
  if (fabs(wheelAccum) < 40) return 1;
  int dir = wheelAccum > 0 ? 1 : -1;
  wheelAccum = 0;
  wheelLockUntil = now + 260;
  clearHoldTimer();
  endReturn();
  int maxS = maxStartFor(&currentCar);
  double next = js_round(displayedStart()) + dir;
  if (next < 0) next = 0;
  if (next > maxS) next = maxS;
  heldStartNull = 0; heldStart = next;
  scheduleRecenter();
  renderHUD();
  if (mode == M_GPS) startGpsLoop();
  return 1;
}
