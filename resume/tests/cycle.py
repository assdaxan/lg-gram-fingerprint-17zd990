# SPDX-License-Identifier: GPL-2.0-or-later
import os
import time
import unittest

from fprintd import FPrintdVirtualStorageDeviceBaseTest, GLib, ctx

BASELINE = os.getenv("EXPECT_OLD_BUG") == "1"


class Cycle(FPrintdVirtualStorageDeviceBaseTest):
    def setUp(self):
        super().setUp()
        self.assertEqual(
            self.device.get_cached_property("name").unpack(), self.driver_name
        )
        self.assertEqual(len(self.manager.GetDevices()), 1)
        self.assertTrue(self.state_dir.startswith(os.environ["RV"] + "/isolated/"))
        self.assertNotIn("/run/dbus/", os.environ["DBUS_SYSTEM_BUS_ADDRESS"])
        print(
            "ISOLATED",
            os.environ["DBUS_SYSTEM_BUS_ADDRESS"],
            self.driver_name,
            flush=True,
        )
        self.results = []
        self.device.connect("g-signal", self.on_result)
        self.device.Claim("(s)", "testuser")
        self.enroll_image("synthetic-one", finger="right-index-finger")
        self.enroll_image("synthetic-two", finger="right-middle-finger")
        self.device.Release()

    def on_result(self, dev, sender, signal, params):
        if signal in ("VerifyStatus", "EnrollStatus") and params[1]:
            self.results.append((signal, params[0]))

    def await_terminal(self, offset, signal, expected):
        end = time.monotonic() + 3
        while len(self.results) <= offset and time.monotonic() < end:
            ctx.iteration(False)
            time.sleep(0.001)
        self.assertEqual(self.results[offset:], [(signal, expected)])
        print("TERMINAL", offset, signal, expected, flush=True)

    def wait_input(self):
        end = time.monotonic() + 2
        while not self.finger_needed and time.monotonic() < end:
            ctx.iteration(False)
            time.sleep(0.001)
        self.assertTrue(self.finger_needed)

    def sleep_signal(self, operation=None):
        offset = len(self.results)
        self.logind_obj.EmitSignal("", "PrepareForSleep", "b", [True])
        self.wait_released_delay_inhibitor(timeout=3)
        if operation:
            self.await_terminal(
                offset, operation.title() + "Status", operation + "-unknown-error"
            )

    def wake_signal(self):
        self.logind_obj.EmitSignal("", "PrepareForSleep", "b", [False])
        self.wait_got_delay_inhibitor(timeout=3)

    def result_on_reclaim(self, expect_failure=False):
        try:
            self.device.Claim("(s)", "testuser")
        except GLib.GError as ex:
            print("RECLAIM_FAILED", ex.message, flush=True)
            if expect_failure and "already been opened" in ex.message:
                return
            raise
        self.assertFalse(expect_failure, "no stale-open failure")
        offset = len(self.results)
        self.device.VerifyStart("(s)", "any")
        self.wait_input()
        self.send_image("synthetic-two")
        self.await_terminal(offset, "VerifyStatus", "verify-match")
        self.device.VerifyStop()
        self.device.Release()
        print("RECLAIM_MATCH_RELEASE OK", flush=True)

    def exercise(self, mode="disconnect", finger="any"):
        bus, dev = self.get_secondary_bus_and_device("testuser")
        dev.VerifyStart("(s)", finger)
        self.wait_input()
        self.sleep_signal("verify")
        if mode == "release":
            dev.VerifyStop()
            try:
                dev.Release()
            except GLib.GError as ex:
                print("RELEASE_ERROR", ex.message, flush=True)
                self.assertIn("busy", ex.message)
        elif mode == "disconnect":
            bus.close_sync(None)
            if BASELINE:
                self.daemon_log.check_line(
                    "Error closing device after disconnect", timeout=2
                )
            else:
                self.daemon_log.check_line("Deferring", timeout=2)
        self.wake_signal()
        if mode == "still_owned":
            with self.assertFprintError("AlreadyInUse"):
                self.device.Claim("(s)", "testuser")
            dev.VerifyStop()
            dev.Release()
        if not bus.is_closed():
            bus.close_sync(None)
        self.result_on_reclaim(BASELINE and mode not in ("still_owned",))

    def test_identify_vanish(self):
        self.exercise()

    def test_identify_release(self):
        self.exercise("release")

    def test_verify_vanish(self):
        self.exercise("disconnect", "right-index-finger")

    def test_verify_release(self):
        self.exercise("release", "right-index-finger")

    def test_valid_owner(self):
        self.exercise("still_owned")

    def test_idle(self):
        self.sleep_signal()
        self.wake_signal()
        self.result_on_reclaim()


if __name__ == "__main__":
    unittest.main(verbosity=2)
