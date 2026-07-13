# Source https://www.apogeeinstruments.com/apogee-usb-sensors-and-linux/

# Usage:
# 
# python.exe -i .\quantum_sensor.py
# q = Quantum()
# q.read()
# q.disconnect()

from serial import Serial
from time import sleep
import logging
import struct

GET_VOLT = bytes.fromhex('5521')
READ_CALIBRATION = bytes.fromhex('8321')
READ_SERIAL_NUM = bytes.fromhex('8721') # The value needs to be casted into int after reading...
GET_LOGGING_COUNT = bytes.fromhex('f321')
ERASE_LOGGED_DATA = bytes.fromhex('f421')

# This needs figuring out:
# SET_CALIBRATION = '\x84%s%s!'
# GET_LOGGED_ENTRY = '\xf2%s!'


class Quantum(object):
    def __init__(self):
        """Initializes class variables, and attempts to connect to device"""
        self.quantum = None
        self.offset = 0.0
        self.multiplier = 0.0
        self.serial_num = 0
        self.connect()

    def connect(self):
        """This function creates a Serial connection with the defined comport
        and attempts to read the calibration values"""
        port = 'COM8' # you'll have to check your device manager and put the actual com port here
        self.quantum = Serial(port, 115200, timeout=0.5)
        logging.info('Connected to the device: %s', self.quantum)
        try:
            self.quantum.write(READ_CALIBRATION)
            multiplier = self.quantum.read(5)[1:]
            self.multiplier = struct.unpack('<f', multiplier)[0]
            offset = self.quantum.read(4)
            self.offset = struct.unpack('<f', offset)[0]
        except Exception as ex:
            logging.error('Failed to read initial values: %s', ex)
            self.quantum = None
            
    def disconnect(self):
        if self.quantum:
            self.quantum.close()
            self.quantum = None
            logging.info('Disconnected from the device.')

    def serial_number(self):
        if not self.serial_num:
            try:
                self.quantum.write(READ_SERIAL_NUM)
                serial_num = self.quantum.read(5)[1:]
                self.serial_num = int(struct.unpack('<f', serial_num)[0])
            except Exception as ex:
                logging.error('Failed to read the serial number: %s', ex)
        return self.serial_num

    def read(self):
        """This function converts the voltage to micromoles"""
        voltage = self.__read_average_voltage()
        if voltage == -1:
            return voltage
        # this next line converts volts to micromoles
        micromoles = (voltage - self.offset) * self.multiplier * 1000
        if micromoles < 0:
            micromoles = 0
        return micromoles

    def __read_average_voltage(self):
        """This function averages 5 readings over 1 second and returns
        the result."""
        if not self.quantum:
            try:
                self.connect()
            except Exception as ex:
                logging.error('Failed to connect to the device: %s', ex)
                return
        # store the responses to average
        response_list = []
        # change to average more or less samples over the given time period
        number_to_average = 5
        # change to shorten or extend the time duration for each measurement
        # be sure to leave as floating point to avoid truncation
        number_of_seconds = 1.0
        while len(response_list) < number_to_average:
            try:
                self.quantum.write(GET_VOLT)
                response = self.quantum.read(5)[1:]
            except Exception as ex:
                logging.error('Failed to read voltage: %s', ex)
                return -1
            else:
                if not response:
                    logging.warning('Reading voltage returned empty response.')
                    continue
                # if the response is not 4 bytes long, this line will raise
                # an exception
                voltage = struct.unpack('<f', response)[0]
                response_list.append(voltage)
                sleep(number_of_seconds/number_to_average)
        return sum(response_list)/len(response_list)
