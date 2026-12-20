# SPDX-License-Identifier: GPL-2.0-or-later
"""Additional recovery checks. Run only with the private D-Bus test environment."""

import os
import time
import unittest

import overlap
from fprintd import GLib, ctx


class Events(overlap.Overlap):
    def assert_removed(self):
        end = time.monotonic() + 3.0
        while time.monotonic() < end:
            if not self.manager.GetDevices():
                break
            ctx.iteration(False)
            time.sleep(0.01)
        self.assertIsNone(self.daemon.poll())
        self.assertEqual(self.manager.GetDevices(), [])
        with self.assertFprintError("NoSuchDevice"):
            self.manager.GetDefaultDevice()

    def test_event_no_new_client(self):
        self.interrupt()
        self.send_sleep(200)
        self.wake_signal()
        self.daemon_log.check_line("Finished deferred close", timeout=3)
        self.assertFalse(self.finger_needed)
        self.result_on_reclaim()

    def test_event_unplug_with_waiter(self):
        self.interrupt()
        self.send_sleep(450)
        self.wake_signal()
        self.call_device_method_async("Claim", "(s)", ("testuser",))
        self.daemon_log.check_line("Claim waiting for deferred close", timeout=2)
        self.send_remove()
        with self.assertFprintError("Internal"):
            self.wait_for_device_reply("Claim")
        self.assert_removed()

    def test_event_resuspend_during_recovery(self):
        self.interrupt()
        self.send_sleep(350)
        self.wake_signal()
        self.sleep_signal()
        self.wake_signal()
        self.result_on_reclaim()

    def test_event_resuspend_waiter(self):
        self.interrupt()
        self.send_sleep(350)
        self.wake_signal()
        self.call_device_method_async("Claim", "(s)", ("testuser",))
        self.daemon_log.check_line("Claim waiting for deferred close", timeout=2)
        self.sleep_signal()
        self.wake_signal()
        try:
            self.wait_for_device_reply("Claim")
        except GLib.Error as err:
            self.assertIn("net.reactivated.Fprint.Error.Internal", err.message)
        else:
            self.device.Release()
        self.result_on_reclaim()


if __name__ == "__main__":
    assert os.environ.get("EXPECT_OLD_BUG") == "0"
    loader = unittest.TestLoader()
    loader.testMethodPrefix = "test_event_"
    suite = loader.loadTestsFromTestCase(Events)
    raise SystemExit(
        not unittest.TextTestRunner(verbosity=2).run(suite).wasSuccessful()
    )
