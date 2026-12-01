import time
import unittest
from trigger_control import Simulation, command, quantize


class ControlTests(unittest.TestCase):
    def test_pd_command_vector(self):
        self.assertEqual(command(2, 7), bytes.fromhex("AA 02 07 00 00 00 00 63"))

    def test_quantization(self):
        self.assertEqual(quantize(3_000_000, 50), (17, 9))
        self.assertEqual(quantize(1, 50), (50_000_000, 25_000_000))

    def test_simulation_finite_and_persistent_disconnect(self):
        sim = Simulation()
        sim.write(0x12, 1)
        sim.write(0x15, 0)
        sim.started -= 1
        self.assertEqual(sim.read(0x21), 1)
        self.assertEqual(sim.read(0x20), 0)
        sim.close()
        self.assertEqual(sim.read(0x21), 1)


if __name__ == "__main__":
    unittest.main()
