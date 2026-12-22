// Included by checks.cpp within the shared test fixture.
    for (int axis : {5, 6}) {
        Mapping m;
        m.btn[0] = 0;
        m.axes[3] = axis;
        CHECK(!allowedButton(m, 10, axis + 10));
        m.btn[10] = axis + 10;
        normalizeMapping(m);
        CHECK(!m.btn[10] && m.axes[3] == axis);
        m.axes[3] = axis - 1;
        m.btn[10] = axis + 10;
        m.cycleAxis(3, 1);
        CHECK(m.axes[3] != axis);
        m.cycleAxis(3, -1);
        CHECK(m.axes[3] == axis - 1);
        m.device = 4;
        m.cycleAxis(3, 1);
        CHECK(m.axes[3] == axis && allowedButton(m, 10, axis + 10));
    }
    puts("PASS trigger and Menu conflicts in either edit order, profile load and raw joystick");
    SetErrorMode(SEM_NOGPFAULTERRORBOX | SEM_FAILCRITICALERRORS);
