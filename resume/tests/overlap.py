# SPDX-License-Identifier: GPL-2.0-or-later
import unittest

import cycle
from fprintd import FPrint, Gio, GLib


class Overlap(cycle.Cycle):
    def interrupt(self):
        bus, dev = self.get_secondary_bus_and_device("testuser")
        dev.VerifyStart("(s)", "any")
        self.wait_input()
        self.sleep_signal("verify")
        bus.close_sync(None)
        self.daemon_log.check_line("Deferring busy close", timeout=3)

    def test_overlap_claim(self):
        self.interrupt()
        self.send_sleep(300)
        self.wake_signal()
        self.result_on_reclaim()
        self.daemon_log.check_line("Claim waiting for deferred close", timeout=1)

    def test_overlap_competing(self):
        self.interrupt()
        self.send_sleep(550)
        self.wake_signal()
        third_bus, third = self.get_secondary_bus_and_device()
        self.call_device_method_async("Claim", "(s)", ("testuser",))
        self.daemon_log.check_line("Claim waiting for deferred close", timeout=2)
        with self.assertFprintError("AlreadyInUse"):
            third.Claim("(s)", "testuser")
        third_bus.close_sync(None)
        self.wait_for_device_reply("Claim")
        self.device.Release()
        self.result_on_reclaim()

    def test_still_suspended(self):
        self.interrupt()
        with self.assertFprintError("Internal"):
            self.device.Claim("(s)", "testuser")
        self.daemon_log.check_line("Deferring busy close", timeout=1)
        self.wake_signal()
        self.result_on_reclaim()

    def test_cleanup_error_is_reported(self):
        self.interrupt()
        self.send_sleep(300)
        self.send_error(FPrint.DeviceError.GENERAL)
        self.wake_signal()
        with self.assertFprintError("Internal"):
            self.device.Claim("(s)", "testuser")
        self.daemon_log.check_line("Deferred close for device 0 failed", timeout=1)
        self.result_on_reclaim()

    def test_refuse_unauthorized(self):
        self.interrupt()
        self.wake_signal()
        self._polkitd_obj.SetAllowed([""])
        with self.assertFprintError("PermissionDenied"):
            self.device.Claim("(s)", "")
        self.polkitd_allow_all()
        self.result_on_reclaim()

    def test_reject_nonmatch(self):
        self.interrupt()
        self.wake_signal()
        self.device.Claim("(s)", "testuser")
        offset = len(self.results)
        self.device.VerifyStart("(s)", "any")
        self.wait_input()
        self.send_image("unregistered")
        self.await_terminal(offset, "VerifyStatus", "verify-no-match")
        self.device.VerifyStop()
        self.device.Release()
        self.result_on_reclaim()

    def test_vanishing_new_claim(self):
        self.interrupt()
        self.send_sleep(200)
        self.wake_signal()
        third_bus, third = self.get_secondary_bus_and_device()
        third.call(
            "Claim",
            GLib.Variant("(s)", ("testuser",)),
            Gio.DBusCallFlags.NONE,
            2000,
            None,
            None,
        )
        self.daemon_log.check_line("Claim waiting for deferred close", timeout=2)
        third_bus.close_sync(None)
        self.daemon_log.check_line("Finished deferred close", timeout=3)
        self.daemon_log.check_line(
            "Completing action FPI_DEVICE_ACTION_CLOSE", timeout=3
        )
        self.result_on_reclaim()

    def test_repeated(self):
        for i in range(10):
            self.interrupt()
            self.wake_signal()
            self.result_on_reclaim()
        print("TEN_CONSECUTIVE_CYCLES_OK", flush=True)

    def test_enroll_interruption(self):
        bus, dev = self.get_secondary_bus_and_device("testuser")
        dev.EnrollStart("(s)", "left-middle-finger")
        self.wait_input()
        self.sleep_signal("enroll")
        bus.close_sync(None)
        self.daemon_log.check_line("Deferring busy close", timeout=2)
        self.wake_signal()
        self.result_on_reclaim()
        self.assertCountEqual(
            self.device.ListEnrolledFingers("(s)", "testuser"),
            ["right-index-finger", "right-middle-finger"],
        )


if __name__ == "__main__":
    unittest.main(verbosity=2)
