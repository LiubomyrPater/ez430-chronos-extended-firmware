#!/usr/bin/env python3
# -*- coding: utf-8 -*-
###################################################################################################
# ChronosTool.py
# Tool for programming TI eZ430-Chronos watches
# (C) 2011, Christiane Ruetten, cr@23bit.net
#
# Released under GPLv2, see http://www.gnu.org/licenses/gpl-2.0.html
#
# The included ram_based_updater.txt binary blob rfbsl code is
# (C) 2010 Texas Instruments Inc., released under the following license:
#
# *************************************************************************************************
#
#       Copyright (C) 2010 Texas Instruments Incorporated - http://www.ti.com/
#
#
#         Redistribution and use in source and binary forms, with or without
#         modification, are permitted provided that the following conditions
#         are met:
#
#           Redistributions of source code must retain the above copyright
#           notice, this list of conditions and the following disclaimer.
#
#           Redistributions in binary form must reproduce the above copyright
#           notice, this list of conditions and the following disclaimer in the
#           documentation and/or other materials provided with the
#           distribution.
#
#           Neither the name of Texas Instruments Incorporated nor the names of
#           its contributors may be used to endorse or promote products derived
#           from this software without specific prior written permission.
#
#         THIS SOFTWARE IS PROVIDED BY THE COPYRIGHT HOLDERS AND CONTRIBUTORS
#         "AS IS" AND ANY EXPRESS OR IMPLIED WARRANTIES, INCLUDING, BUT NOT
#         LIMITED TO, THE IMPLIED WARRANTIES OF MERCHANTABILITY AND FITNESS FOR
#         A PARTICULAR PURPOSE ARE DISCLAIMED. IN NO EVENT SHALL THE COPYRIGHT
#         OWNER OR CONTRIBUTORS BE LIABLE FOR ANY DIRECT, INDIRECT, INCIDENTAL,
#         SPECIAL, EXEMPLARY, OR CONSEQUENTIAL DAMAGES (INCLUDING, BUT NOT
#         LIMITED TO, PROCUREMENT OF SUBSTITUTE GOODS OR SERVICES; LOSS OF USE,
#         DATA, OR PROFITS; OR BUSINESS INTERRUPTION) HOWEVER CAUSED AND ON ANY
#         THEORY OF LIABILITY, WHETHER IN CONTRACT, STRICT LIABILITY, OR TORT
#         (INCLUDING NEGLIGENCE OR OTHERWISE) ARISING IN ANY WAY OUT OF THE USE
#         OF THIS SOFTWARE, EVEN IF ADVISED OF THE POSSIBILITY OF SUCH DAMAGE.
#
# *************************************************************************************************
#
###################################################################################################
version = "0.3"
# Changelog:
#   0.1 - public preview version
#   0.2 - import rewritten
#       - sync time accuracy fix
#   0.3 - verbosity option
#       - noreset option
#       - acceleration data streaming
###################################################################################################

import sys
import os
import serial
import time
import zlib
import subprocess
import datetime

###################################################################################################
class CBMcmd():
    "Class for handling Chronos Base Module commands"

    def __init__( self, opcode, payload=[] ):
        self.opcode = opcode
        self.payload = bytearray( payload )
        self.len = len( self.payload ) + 3

    def opcode( self, opcode ):
        self.opcode = opcode

    @staticmethod
    def maxlen():
        return 28

    def len( self ):
        return self.len

    def payload( self, payload ):
        self.payload = bytearray( payload )
        self.len = len( self.payload ) + 3

    def tobytes( self ):
        return bytearray( [0xff, self.opcode, self.len]  ) + bytearray( self.payload )

    def tostr( self ):
        return bytes( self.tobytes() )

    def tohex( self ):
        return self.tobytes().hex()

    def getitem( self ):
        return self.tobytes()

###################################################################################################
class CBMpayload:
    "Class for handling Chronos Base Module command payloads"

    def __init__( self, data ):
        self.data = bytearray( data )

    @staticmethod
    def maxlen():
        return CBMcmd.maxlen()

    def tocmd( self, opcode ):
        return CBMcmd( opcode, self.data )

###################################################################################################
class CBMburst:
    "Class for handling Chronos Base Module bursts"

    max_burst_len = 0xf7

    def __init__( self, type, data ):
        self.type = type
        self.data = bytearray( data )
        self.len = len( self.data ) + 2

    @classmethod
    def maxlen( cls ):
        return cls.max_burst_len

    @classmethod
    def setmaxlen( cls, len ):
        cls.max_burst_len = len
        if opt.verbose:
            print("Maximum CBM burst length set to", hex( len ), file=sys.stderr)

    def topayloads( self ):
        #Reshape each burst into payloads
        max_payload_len = CBMpayload.maxlen()
        payloads = []
        burst = bytearray( [self.type, self.len-2] ) + self.data
        while burst:
            payload = CBMpayload( burst[:max_payload_len] )
            burst = burst[max_payload_len:]
            payloads.append( payload )
        return payloads

###################################################################################################
class CBMchunk:
    "Class for Chronos Base Module chunks"

    def __init__( self, address, data ):
        self.address = address
        self.data = bytearray( data )
        self.len = len( self.data ) + 2

    def tobursts( self ):
        #Reshape chunk into burst sequences
        max_burst_len = CBMburst.maxlen()
        bursts = []
        chunk = bytearray( [self.address>>8, self.address&0xff] ) + self.data
        nr = 0
        while chunk:
            if nr == 0:
                #First burst
                burst_id = 0x01
            else:
                #Consecutive bursts
                burst_id = 0x02
            nr += 1
            burst = CBMburst( burst_id, chunk[:max_burst_len] )
            chunk = chunk[max_burst_len:]
            bursts.append( burst )
        return bursts

###################################################################################################
class CBMtimechunk( CBMchunk ):
    "Chunk holding the firmware's flash_time block (see boot.c), filled in right before sending"

    magic = b"OCRFTIME"
    size = 18       # magic[8], year[2], mon, day, dow, hour, min, sec, applied[2]

    def tobursts( self ):
        bursts = CBMchunk.tobursts( self )
        if len( bursts ) != 1:
            print("ERROR: flash time chunk does not fit into one burst", file=sys.stderr)
            sys.exit( 9 )
        bursts[0].flash_time = True
        return bursts

    @staticmethod
    def fill( burst ):
        t = datetime.datetime.fromtimestamp( round( time.time() ) + opt.time_offset )
        # burst data: address[2], magic[8], then the time fields
        burst.data[10:18] = bytearray( [ t.year & 0xff, t.year >> 8, t.month, t.day,
            ( t.weekday() + 1 ) % 7, t.hour, t.minute, t.second ] )
        print("Setting watch time to", t.strftime( "%Y-%m-%d %H:%M:%S" ))

###################################################################################################
class CBMdata:
    "Class for Chronos Base Module chunked data"

    def __init__( self, data=[] ):
        self.chunks = []
        self.data = bytearray( data )

    def importtxt( self, src ):
        if isinstance( src, str ):
            if os.path.exists( src ):
                file = open( src, "r" )
                input = file.read()
                file.close()
            else:
                input = src
        elif isinstance( src, list ):
            input = src
        elif isinstance( src, ( bytes, bytearray ) ):
            input = src.decode( 'ascii' )
        else:
            print("ERROR: unable to handle argument to importtxt", file=sys.stderr)
            sys.exit( 9 )

        # Flatten string by removing spaces and newlines
        input = input.replace( ' ', '' ).replace( '\r', '' ).replace( '\n', '' )

        # Minimal sanity check
        if input[0] != '@' or input[-1] != 'q':
            print("ERROR: malformed import data", file=sys.stderr)
            sys.exit( 9 )

        # Remove first @ and final q and split into chunks
        chunks = input[1:-1].split( '@' )

        # Iterate chunks, append to instance
        for chunk in chunks:
            # First two bytes are address
            address = int( chunk[:4], 16 )
            data = bytearray.fromhex( chunk[4:] )
            if opt.verbose:
                print("Chunk at address @" + hex(address) + ", length", len(data), file=sys.stderr)
            self.chunks.append( CBMchunk( address, data ) )

    def tochunks( self ):
        return self.chunks

    def split_flash_time( self ):
        # Put the flash time block into its own chunk, which gets filled in
        # right before sending. The firmware places it at the top of flash,
        # so it is sent after the code, just before the interrupt vectors.
        # (The RF updater ignores a block sent last, after the vectors.)
        for i, chunk in enumerate( self.chunks ):
            pos = chunk.data.find( CBMtimechunk.magic )
            if pos < 0:
                continue
            end = pos + CBMtimechunk.size
            parts = [ CBMchunk( chunk.address, chunk.data[:pos] ),
                      CBMtimechunk( chunk.address + pos, chunk.data[pos:end] ),
                      CBMchunk( chunk.address + end, chunk.data[end:] ) ]
            self.chunks[i:i+1] = [ part for part in parts if part.data ]
            if opt.verbose:
                print("Flash time block at address @" + hex(chunk.address + pos), file=sys.stderr)
            return True
        return False

###################################################################################################
class CBM:
    "Class for the Chronos Base Module"

    def __init__( self, device_name ):
        if opt.verbose:
            print('Using Chronos Base Module on', device_name, file=sys.stderr)
        #opt will be decomissioned by the time __del__ is called
        self.optverbose = opt.verbose
        self.device = serial.Serial( device_name, 115200, timeout = 1 )
        self.allstatus()
        if opt.reset:
            self.reset()
            self.allstatus()
        #Original Chronos tool reads twice
        response = self._wbsl_getmaxpayload()
        response = self._wbsl_getmaxpayload()
        CBMburst.setmaxlen( response.payload[0] )
        self.allstatus()

    def __del__( self ):
        if self.optverbose:
            print('Closing Chronos Base Module at', self.device.port, file=sys.stderr)
        #self.reset()
        self.device.close()

    def send( self, cmd ):
        self.device.write( cmd.tostr() )
        time.sleep( 0.015 )
        if opt.verbose:
            print('SENT:', cmd.tohex(), file=sys.stderr)
        response = bytearray( self.device.read( 3 ) )
        if len( response ) < 3:
            print("ERROR: no response from Base Module (got %d bytes)" % len( response ), file=sys.stderr)
            sys.exit( 8 )
        if response[2] > 3:
            response += bytearray( self.device.read( response[2]-3 ) )
        self.response = CBMcmd( response[1], response[3:] )
        if opt.verbose:
            print('RECV:', self.response.tohex(), file=sys.stderr)
        return self.response

    def sendcmd( self, opcode, payload=[] ):
        cmd = CBMcmd( opcode, payload )
        return self.send( cmd )

    def _reset( self ):
        return self.sendcmd( 0x01 )     #BM_Reset

    def _getstatus( self ):
        return self.sendcmd( 0x00, [0x00] ) #BM_GetStatus

    def _br_stop( self ):
        return self.sendcmd( 0x06 )     #BM_BR_Stop

    def _spl_start( self ):
        return self.sendcmd( 0x07 )     #BM_SPL_Start

    def _spl_getdata( self ):
        return self.sendcmd( 0x08, [0x00, 0x00, 0x00, 0x00] )   #BM_GetData

    def _spl_stop( self ):
        return self.sendcmd( 0x09 )     #BM_SPL_Stop

    def _sync_start( self ):
        return self.sendcmd( 0x30 )     #BM_SYNC_Start

    def _sync_getbufferstatus( self ):
        return self.sendcmd( 0x32, [0x00] ) #BM_SYNC_GetBufferStatus

    def _sync_readbuffer( self ):
        return self.sendcmd( 0x33, [0x00] ) #BM_SYNC_ReadBuffer

    def _wbsl_start( self ):
        return self.sendcmd( 0x40 )     #BM_WBSL_Start

    def _wbsl_stop( self ):
        return self.sendcmd( 0x46 )     #BM_WBSL_Stop

    def _wbsl_getstatus( self ):
        return self.sendcmd( 0x41, [0x00] ) #BM_WBSL_GetStatus

    def _wbsl_getmaxpayload( self ):
        return self.sendcmd( 0x49, [0x00] ) #BM_WBSL_GetMaxPayload

    def _wbsl_getpacketstatus( self ):
        return self.sendcmd( 0x48, [0x00] ) #BM_WBSL_GetPacketStatus

    def reset( self ):
        self._reset()
        return self._getstatus()

    def spl_start( self ):
        return self._spl_start()

    def spl_getdata( self ):
        return self._spl_getdata().payload

    def _bit_value( self, val, bit_nr ):
        return ( val >> bit_nr ) & 1

    def _mgrav_accel( self, raw ):
        # Conversion values from data to mgrav taken
        # from CMA3000-D0x datasheet (rev 0.4, table 4)
        mgrav_per_bit = [ 18, 36, 71, 143, 286, 571, 1142 ]

        # fix signedness: uint8 to int8
        if raw > 128:
            sign = -1
            absraw = -raw
        else:
            sign = 1
            absraw = raw

        mgrav = 0
        for n in range( 7 ):
            mgrav += mgrav_per_bit[n] * self._bit_value( absraw, n )

        return sign * mgrav / 1000.0

    def spl_getaccel( self ):
        data = self._spl_getdata().payload
        ret = [ False, 0, 0, 0 ]
        if data[0] == 0x01:
            xval = data[1]
            yval = data[2]
            zval = data[3]
            if opt.raw:
                # just fix signedness
                if xval > 128: xval -= 256
                if yval > 128: yval -= 256
                if zval > 128: zval -= 256
            else:
                # mgrav conversion and g/2 Z axis shift
                xval = self._mgrav_accel( xval )
                yval = self._mgrav_accel( yval )
                zval = self._mgrav_accel( zval ) + 0.42
            ret = [ True, xval, yval, zval ]
        return ret

    def spl_stop( self ):
        self._spl_start()
        return self._spl_stop()

    def sync_start( self ):
        return self._sync_start().payload

    def sync_getbufferstatus( self ):
        return self._sync_getbufferstatus().payload

    def wbsl_start( self ):
        #self.spl_stop()
        #time.sleep( 0.5 )
        #self._br_stop()
        #time.sleep( 1.0 )
        ret = self._wbsl_start().payload
        time.sleep( 0.1 )
        return ret

    def wbsl_stop( self ):
        return self._wbsl_stop().payload

    def getstatus( self ):
        return self._getstatus().payload

    def wbsl_getstatus( self ):
        return self._wbsl_getstatus().payload

    def wbsl_getpacketstatus( self ):
        return self._wbsl_getpacketstatus().payload

    def allstatus( self ):
        return [self.getstatus(), self.wbsl_getstatus(), self.wbsl_getpacketstatus()]

    def sendburst( self, burst ):
        for payload in burst.topayloads():
            ret = self.send( payload.tocmd( 0x47 ) )
        return ret

    def sendburstheader( self, bursts ):
        #Construct initial info block
        nr_of_bursts = len( bursts )
        payload = bytearray( [0x00, nr_of_bursts&0xff, nr_of_bursts>>8] )
        return self.sendcmd( 0x47, payload )

    def _sync_payload( self, celsius, meters ):
        dt = datetime.datetime.now()
        payload = bytearray( 0x13 )
        payload[0x00] = 0x03                # SYNC_AP_CMD_SET_WATCH
        payload[0x01] = dt.hour+0x80        # 24 h
        payload[0x02] = dt.minute
        payload[0x03] = dt.second
        payload[0x04] = dt.year >> 8
        payload[0x05] = dt.year & 0xff
        payload[0x06] = dt.month
        payload[0x07] = dt.day
        # alarm, temperature and altitude: ignored by this firmware
        payload[0x0a] = (celsius*10)>>8 & 0xff
        payload[0x0b] = (celsius*10)&0xff
        payload[0x0c] = meters>>8 & 0xff
        payload[0x0d] = meters&0xff
        return payload

    def _sync_ack( self, payload, accept, tries, poll=0.1 ):
        """Queue a sync command again every second until the watch's reply
        in the access point's buffer passes accept(reply)."""
        for i in range( tries ):
            self.sendcmd( 0x31, payload ) #BM_SYNC_SendCommand
            for j in range( int( 1 / poll ) ):
                time.sleep( poll )
                st = self.sync_getbufferstatus()
                if st and st[0]:
                    reply = self._sync_readbuffer().payload
                    if opt.verbose:
                        print( "watch replied:", reply.hex(), file=sys.stderr )
                    if accept( reply ):
                        return reply
        return None

    def _event_payloads( self, path ):
        """The events file as EV_ITEM commands, parsed like the build does
        (tools/make_events.py), and the list id for EV_COMMIT."""
        root = os.path.join( os.path.dirname( os.path.abspath( __file__ ) ), ".." )
        sys.path.insert( 0, os.path.join( root, "tools" ) )
        import make_events
        melodies = sorted( f[:-6] for f in os.listdir( os.path.join( root, "melodies" ) )
                           if f.endswith( ".rtttl" ) )
        events = make_events.parse_events( path, melodies )
        if len( events ) > 36:
            raise ValueError( "%s: more than 36 events for the radio" % path )
        items = []
        for i, ( mon, day, hh, mm, year, text, melody ) in enumerate( events ):
            p = bytearray( 0x13 )
            p[0], p[1], p[2], p[3] = 0x10, i, day, mon      # EV_ITEM
            p[4], p[5], p[6], p[7] = year >> 8, year & 0xff, hh, mm
            p[8:8 + len( text )] = text.encode()
            p[13] = melody
            items.append( p )
        list_id = zlib.crc32( b"".join( bytes( p[2:14] ) for p in items ) ) & 0xffff
        return items, list_id

    def _sync_end( self ):
        """END (0x12): the watch ends the session, radio off; after an
        error, so it does not wait for the time until its timeout."""
        c = bytearray( 0x13 )
        c[0] = 0x12
        if self._sync_ack( c, lambda r: len( r ) >= 5 and r[0] == 0x03
                           and r[1] == 0x7e and r[2] == 0x12, 5 ) is None:
            print( "The watch did not confirm END." )

    def spl_sync( self, dt=[], celsius=0, meters=0, events=None ):
        """Set the watch time over SimpliciTI (RADIO > SYNC on the watch),
        before that optionally send the event list for EVENT.

        BM_SPL_Start starts SimpliciTI on the access point, BM_SYNC_Start
        switches it to sync mode (BM_SYNC_Start alone left it idle). Its
        status byte does not tell whether the watch is linked (it said
        "3" right away, 2026-10-08), so each command is queued again every
        second until the watch confirms it with a status packet, which
        shows up in the access point's buffer (BM_SYNC_GetBufferStatus /
        ReadBuffer). The time goes last: setting it ends SYNC."""
        items = None
        if events:
            items, list_id = self._event_payloads( events )
            print( "%d events from %s" % ( len( items ), events ) )
        self.spl_start()
        time.sleep( 0.2 )
        self.sync_start()
        print("Open RADIO > SYNC on the watch and press # (waiting up to 90 s)...")
        wait = 90
        if items is not None:
            for p in items:
                i = p[1]
                ok = self._sync_ack( p, lambda r: len( r ) >= 5 and r[0] == 0x03
                                     and r[1] == 0x7e and r[2] == 0x10 and r[3] == i,
                                     wait )
                if ok is None or ok[4]:
                    print( "Event %d not accepted by the watch." % ( i + 1 ) )
                    if ok is not None or i:
                        self._sync_end()
                    self.spl_stop()
                    return
                print( "  event %d/%d" % ( i + 1, len( items ) ) )
                wait = 10
            c = bytearray( 0x13 )
            c[0], c[1], c[2], c[3] = 0x11, len( items ), list_id >> 8, list_id & 0xff
            ok = self._sync_ack( c, lambda r: len( r ) >= 5 and r[0] == 0x03
                                 and r[1] == 0x7e and r[2] == 0x11, wait )
            if ok is None or ok[4]:
                print( "The watch did not store the event list." )
                self._sync_end()
                self.spl_stop()
                return
            print( "Event list stored (%d events)." % len( items ) )
            wait = 10
        reply = self._sync_ack( self._sync_payload( celsius, meters ),
                                lambda r: len( r ) >= 8 and r[0] == 0x03 and r[1] & 0x80,
                                wait, poll=0.25 )
        if reply is None:
            print("No answer from the watch.")
        else:
            print( "Watch time set: %04d-%02d-%02d %02d:%02d:%02d" % (
                ( reply[4] << 8 ) | reply[5], reply[6], reply[7],
                reply[1] & 0x7f, reply[2], reply[3] ) )
        self.spl_stop()

    def spl_range( self ):
        """Range test with RADIO > RANGE of the watch, SimpliciTI set.

        BM_SPL_Start puts the access point into SimpliciTI data mode; its
        stack answers the watch's pings by itself. After each ping the
        watch sends a report [0x03, sequence, RSSI, percent]; the access
        point keeps the last one (BM_GetData). Shown per report: what the
        watch sees (RSSI of the dongle's answer, answered pings of the
        last 10) and how many reports the dongle missed."""
        self.spl_start()
        print("Open RADIO > RANGE on the watch and press #. Ctrl+C stops.")
        last_seq = None
        last_time = time.time()
        got = missed = 0
        warned = False
        try:
            while True:
                data = self.spl_getdata()
                now = time.time()
                if len( data ) >= 4 and data[0] == 0x03 and data[1] != last_seq:
                    if last_seq is not None:
                        missed += ( data[1] - last_seq - 1 ) & 0xff
                    got += 1
                    last_seq = data[1]
                    last_time = now
                    warned = False
                    if data[2] == 0x80:
                        rssi = "  no answer"
                    else:
                        rssi = "%4d dBm" % ( data[2] - 256 if data[2] > 127 else data[2] )
                    print( "%s  #%3d  watch: %s, %3d %% answered   dongle: %d reports, %d missed" % (
                        time.strftime( "%H:%M:%S" ), data[1], rssi, data[3], got, missed ) )
                elif opt.verbose and len( data ) >= 4 and data[0] != 0x03:
                    print( "data:", bytes( data ).hex(), file=sys.stderr )
                if last_seq is not None and now - last_time > 3 and not warned:
                    print( "%s  no report from the watch for 3 s" % time.strftime( "%H:%M:%S" ) )
                    warned = True
                time.sleep( 0.25 )
        except KeyboardInterrupt:
            print()
        self.spl_stop()

    def spl_keys( self, keys ):
        """RADIO > CLICK of the watch (SimpliciTI set): a key remote. The
        watch sends [0x02, key, sequence, 0] in the dongle's data mode for
        UP (0x30), DOWN (0x40) and # (0x20); the access point keeps the
        last packet (BM_GetData), a new sequence number is a new press.
        The keys are pressed with xdotool (X11)."""
        names = { 0x30: keys[0], 0x40: keys[1], 0x20: keys[2] }
        self.spl_start()
        print("Open RADIO > CLICK on the watch and press #. Ctrl+C stops.")
        print("UP: %s, DOWN: %s, #: %s" % tuple( keys ))
        stale = bytes( self.spl_getdata() )     # left from an earlier session
        last_seq = None
        try:
            while True:
                data = bytes( self.spl_getdata() )
                if len( data ) >= 4 and data[0] == 0x02 and data != stale and data[2] != last_seq:
                    last_seq = data[2]
                    key = names.get( data[1] )
                    print( "%s  #%3d  %s" % ( time.strftime( "%H:%M:%S" ), data[2], key or "unknown key %02x" % data[1] ) )
                    if key:
                        try:
                            subprocess.run( [ "xdotool", "key", key ], check=False )
                        except FileNotFoundError:
                            print( "xdotool not found, keys are only printed", file=sys.stderr )
                time.sleep( 0.05 )
        except KeyboardInterrupt:
            print()
        self.spl_stop()

    def transmitburst( self, data ):
        self.wbsl_start()
        time.sleep( 0.5 )

        chunklist = data.tochunks()
        burstlist = []
        for chunk in chunklist:
            burstlist += chunk.tobursts()

        for burst in burstlist:
            done = 0
            while not done:
                status = self.wbsl_getpacketstatus()[0]
                if   status == 1:   #WBSL_DISABLED
                    time.sleep( 0.2 )
                elif status == 2:   #WBSL_PROCESSING
                    time.sleep( 0.1 )
                elif status == 4:   #WBSL_WAITFORSIZE
                    self.sendburstheader( burstlist )
                elif status == 8:   #WBSL_WAITFORDATA
                    if burstlist:
                        if getattr( burstlist[0], 'flash_time', False ):
                            CBMtimechunk.fill( burstlist[0] )
                        self.sendburst( burstlist[0] )
                        burstlist = burstlist[1:]
                    else:
                        if opt.verbose:
                            print("WARNING: Burstlist underflow", file=sys.stderr)
                        time.sleep(0.05)
                else:           #WBSL_COMPLETE
                    done = 1
                    break
        self.wbsl_stop()

    def wbsl_sync( self, events=None, timeout=90.0 ):
        """RADIO > SYNC of the watch, WBSL set: one radio flashing session
        whose packets are the sync commands (the same bytes as over
        SimpliciTI, modules/sync.c): the event items and the commit if a
        file is given, then the time, filled in right before it goes. The
        dongle sends them as fast as the watch acknowledges (it ends a
        session after a pause). A command the watch does not take is not
        acknowledged: the dongle repeats it, then gives up."""
        cmds = []
        if events:
            items, list_id = self._event_payloads( events )
            print( "%d events from %s" % ( len( items ), events ) )
            cmds = [ bytes( p[:14] ) for p in items ]
            cmds.append( bytes( [ 0x11, len( items ), list_id >> 8, list_id & 0xff ] ) )
        cmds.append( None )         # the time, filled in when it goes
        names = [ "event %d/%d" % ( i + 1, len( cmds ) - 2 ) for i in range( len( cmds ) - 2 ) ]
        names += [ "event list", "time" ] if events else [ "time" ]

        self.wbsl_start()
        print("Open RADIO > SYNC on the watch and press # (waiting up to %d s)..." % timeout)
        start = time.time()
        sent = 0                    # commands handed to the dongle
        last = None
        while True:
            status = self.wbsl_getpacketstatus()[0]
            now = time.time()
            if status == 4:         # WBSL_WAITFORSIZE: the watch answered
                # the watch would read a header with low byte 1 as the
                # discovery answer; one more than sent is fine, the watch
                # is done with the time and the script stops the session
                n = len( cmds ) + ( 1 if len( cmds ) & 0xff == 1 else 0 )
                self.sendcmd( 0x47, [ 0x00, n & 0xff, n >> 8 ] )
                print( "watch found" )
            elif status == 8:       # WBSL_WAITFORDATA: the last one acknowledged
                if sent:
                    print( "  %s" % names[sent - 1] )
                if sent == len( cmds ):
                    break
                c = cmds[sent]
                if c is None:
                    t = datetime.datetime.fromtimestamp( time.time() + 0.05 )
                    c = bytes( [ 0x03, t.hour | 0x80, t.minute, t.second,
                                 t.year >> 8, t.year & 0xff, t.month, t.day ] )
                    last = t
                self.sendburst( CBMburst( 0x02, c ) )
                sent += 1
            elif status in ( 1, 2 ):    # disabled / processing
                if not sent and now - start > timeout:
                    print( "No answer from the watch." )
                    self.wbsl_stop()
                    return
                time.sleep( 0.005 )
            else:
                # session over: after the last command fine, but 128 means
                # the dongle gave up on a command the watch did not take
                if sent == len( cmds ) and status != 128:
                    print( "  %s" % names[sent - 1] )
                    break
                print( "The watch did not take the %s (dongle status %d)." % (
                    names[sent - 1] if sent else "session", status ) )
                self.wbsl_stop()
                return
        self.wbsl_stop()
        if events:
            print( "Event list stored (%d events)." % ( len( cmds ) - 2 ) )
        print( "Watch time set: %s" % last.strftime( "%Y-%m-%d %H:%M:%S" ) )

    @staticmethod
    def _page_chunks( text ):
        """INFO messages, one per line of text, as TEXT commands
        (modules/sync.c): [0x13, offset, total length, up to 16
        characters]; offset 0 starts a message. The watch shows A-Z, 0-9,
        - = ? and blanks: lower case is raised, the rest blank."""
        ok = "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789-=? "
        chunks = []
        for line in text.splitlines():
            t = "".join( c if c in ok else " " for c in line.upper() ).strip()[:32]
            chunks += [ bytes( [ 0x13, i, len( t ) ] ) + t[i:i + 16].encode()
                        for i in range( 0, len( t ), 16 ) ]
        return chunks

    def wbsl_page( self, chunks, still_wanted ):
        """One pager message over WBSL: the dongle waits for the watch's
        check (RADIO > PAGE #, or its background check every 5 minutes),
        then the chunks go as one session. still_wanted() is asked while
        waiting (the message may be withdrawn). True when the watch has it."""
        while still_wanted():
            self.wbsl_start()
            sent = 0
            while still_wanted():
                status = self.wbsl_getpacketstatus()[0]
                if status == 4:     # the watch answered: header
                    if len( chunks ) & 0xff == 1:
                        # a count with low byte 1 reads as a discovery
                        # answer on the watch: pad with NOP
                        chunks = chunks + [ bytes( [ 0x14 ] ) ]
                    n = len( chunks )
                    self.sendcmd( 0x47, [ 0x00, n & 0xff, n >> 8 ] )
                elif status == 8:   # the last one acknowledged
                    if sent == len( chunks ):
                        self.wbsl_stop()
                        return True
                    self.sendburst( CBMburst( 0x02, chunks[sent] ) )
                    sent += 1
                elif status in ( 1, 2 ):
                    time.sleep( 0.01 if sent else 0.1 )
                else:
                    if sent == len( chunks ) and status != 128:
                        self.wbsl_stop()
                        return True
                    break           # over or given up: wait again
            self.wbsl_stop()
            time.sleep( 0.3 )
        return False

    def spl_page( self, chunks, still_wanted ):
        """One pager message over SimpliciTI (sync mode): each chunk is
        queued until the watch confirms it (RADIO > PAGE #)."""
        self.spl_start()
        time.sleep( 0.2 )
        self.sync_start()
        for c in chunks:
            p = bytearray( 0x13 )
            p[:len( c )] = c
            ok = None
            while ok is None and still_wanted():
                ok = self._sync_ack( p, lambda r: len( r ) >= 5 and r[0] == 0x03
                                     and r[1] == 0x7e and r[2] == 0x13 and r[3] == c[1], 30 )
            if ok is None or ok[4]:
                self.spl_stop()
                return False
        self._sync_end()            # the watch's check is over
        self.spl_stop()
        return True

    def page_watch( self, path, log, protocol ):
        """INFO: watch the file; messages written into it (one per line)
        are held until the watch takes them, then the file is emptied and the message added
        to the log. Any program may write into the file."""
        print( "Watching %s for pager messages (log %s). Ctrl+C stops." % ( path, log ) )
        def read():
            try:
                with open( path ) as f:
                    return f.read().strip()
            except OSError:
                return ""
        try:
            while True:
                text = read()
                chunks = self._page_chunks( text )
                if not chunks:
                    time.sleep( 1 )
                    continue
                msgs = []
                for c in chunks:
                    if c[1] == 0:
                        msgs.append( "" )
                    msgs[-1] += c[3:].decode()
                shown = " / ".join( msgs )
                print( "%s  waiting for the watch: %s" % ( time.strftime( "%H:%M:%S" ), shown ) )
                send = self.spl_page if protocol == "smpl" else self.wbsl_page
                if send( chunks, lambda: read() == text ):
                    with open( path, "w" ):
                        pass
                    with open( log, "a" ) as f:
                        f.write( "%s  %s\n" % ( time.strftime( "%Y-%m-%d %H:%M:%S" ), shown ) )
                    print( "%s  delivered" % time.strftime( "%H:%M:%S" ) )
                else:
                    print( "%s  withdrawn or not taken" % time.strftime( "%H:%M:%S" ) )
        except KeyboardInterrupt:
            print()

    def wbsl_test( self, size ):
        "Test burst for WBSL > RECV on the watch (modules/wbsltest.c)"
        payload = bytearray( ( i * 7 + 3 ) & 0xff for i in range( size ) )
        data = CBMdata()
        data.chunks.append( CBMchunk( 0x8000, payload ) )
        # the watch reads whole packets from its 64 byte RX FIFO
        CBMburst.setmaxlen( 48 )
        packets = len( data.chunks[0].tobursts() )
        total = sum( payload ) & 0xffff
        print("Sending %d bytes in %d packets, sum %04x" % ( size, packets, total ))
        print("Start WBSL > RECV on the watch now (Ctrl+C to stop)")
        t = time.time()
        self.transmitburst( data )
        print("Done in %.1f s, the watch should show %04x and %d"
              % ( time.time() - t, total, size ))

    def wbsl_ping( self ):
        "Dongle in WBSL mode for WBSL > PING on the watch, prints its status"
        self.wbsl_start()
        print("WBSL on, start WBSL > PING on the watch (Ctrl+C to stop)")
        last = None
        try:
            while True:
                status = ( self.wbsl_getstatus()[0], self.wbsl_getpacketstatus()[0] )
                if status != last:
                    print(time.strftime( "%H:%M:%S" ), "status", status, "packet status", status[1])
                    last = status
                time.sleep( 0.2 )
        except KeyboardInterrupt:
            pass
        self.wbsl_stop()

    def wbsl_range( self, interval=0.1, giveup=10.0 ):
        "Range test with RADIO > RANGE of the watch, WBSL set: a small packet every interval"
        # The dongle ends the session (status 128) when the next burst does
        # not come soon enough after an acknowledgement (0.5 s: ended,
        # ~0.15 s: went on), so packets go every 0.1 s.
        # Header: the low byte must not be 1 (would read as the discovery
        # answer on the watch).
        total = 0x7FFE
        session = 0
        while True:
            self.wbsl_start()
            session += 1
            print(time.strftime( "%H:%M:%S" ), "session", session,
                  "- waiting for the watch (RADIO > RANGE)")
            seq = 0
            sent = None         # time the packet in flight was handed over
            last = 0            # time the last packet was handed over
            acked = 0           # time of the last acknowledgement
            times = []          # acknowledgement times in this second
            second = int( time.time() )
            try:
                while True:
                    status = self.wbsl_getpacketstatus()[0]
                    now = time.time()
                    if int( now ) != second:
                        second = int( now )
                        if seq:
                            if times:
                                print(time.strftime( "%H:%M:%S" ), "%3d acknowledged, %3.0f ms on average, %4.0f ms max"
                                      % ( len( times ), sum( times ) / len( times ), max( times ) ))
                            else:
                                print(time.strftime( "%H:%M:%S" ), "  0 acknowledged")
                        times = []
                    if status == 4:     # WBSL_WAITFORSIZE: the watch answered
                        self.sendcmd( 0x47, [0x00, total & 0xff, total >> 8] )
                        print(time.strftime( "%H:%M:%S" ), "watch found")
                        sent = now
                    elif status == 8:   # WBSL_WAITFORDATA: last one acknowledged
                        if sent is not None:
                            if seq:
                                times.append( ( now - sent ) * 1000 )
                            acked = now
                            sent = None
                        if now - last >= interval:
                            seq += 1
                            self.sendburst( CBMburst( 0x02, [0x52, seq & 0xff] ) )
                            sent = last = now
                        else:
                            time.sleep( 0.01 )
                    elif status in ( 1, 2 ):    # disabled / processing
                        if sent is not None and now - sent > giveup:
                            print(time.strftime( "%H:%M:%S" ),
                                  "no acknowledgement for %.0f s, new session" % giveup)
                            break
                        time.sleep( 0.01 )
                    else:               # complete or an error: new session
                        print(time.strftime( "%H:%M:%S" ), "session over after %d packets, %.0f ms after the last acknowledgement (dongle status %d), new session"
                              % ( seq, ( now - acked ) * 1000 if acked else 0, status ))
                        break
            except KeyboardInterrupt:
                self.wbsl_stop()
                return
            self.wbsl_stop()
            time.sleep( 0.3 )

    def wbsl_download( self, txtdata ):

        #Prepare data for downloading to watch
        updater = CBMdata()
        updater.importtxt(
"""@1D30
31 40 FE 2B 3C 40 88 29 3D 40 1C 01 B0 13 80 27
3C 40 52 29 3D 40 84 1E 3E 40 36 00 B0 13 40 28
B0 13 0A 25 B0 13 3C 28 20 20 00 20 20 20 20 20
20 00 30 30 00 F5 60 B6 F2 63 D3 D7 70 F7 F3 00
00 00 00 00 86 00 77 C7 95 E6 97 17 F3 67 05 F0
87 85 75 46 C6 37 F5 06 D3 87 C4 C4 02 67 E3 B6
10 08 08 08 F7 F7 F7 F7 20 40 04 80 7F 7F 7F 7F
7F 10 01 80 30 30 30 31 30 32 30 33 30 34 30 35
30 36 30 37 30 38 30 39 31 30 31 31 31 32 31 33
31 34 31 35 31 36 31 37 31 38 31 39 32 30 32 31
32 32 32 33 32 34 32 35 32 36 32 37 32 38 32 39
33 30 33 31 33 32 33 33 33 34 33 35 33 36 33 37
33 38 33 39 34 30 34 31 34 32 34 33 34 34 34 35
34 36 34 37 34 38 34 39 35 30 35 31 35 32 35 33
35 34 35 35 35 36 35 37 35 38 35 39 36 30 36 31
36 32 36 33 36 34 36 35 36 36 36 37 36 38 36 39
37 30 37 31 37 32 37 33 37 34 37 35 37 36 37 37
37 38 37 39 38 30 38 31 38 32 38 33 38 34 38 35
38 36 38 37 38 38 38 39 39 30 39 31 39 32 39 33
39 34 39 35 39 36 39 37 39 38 39 39 20 20 00 20
20 44 4F 4E 45 00 20 20 46 41 49 4C 00 20 52 46
42 53 4C 00 24 0A 24 0A 25 0A 26 0A 21 0A 22 0A
23 0A 25 0A 20 0A 20 0A 24 0A 2B 0A 2B 0A 2A 0A
29 0A 28 0A 27 0A 20 0A 24 0A 28 0A 07 00 AD 00
BA 5E BA 11 05 00 AD 00 00 00 1B 15 7A 40 0A 00
7B 40 03 00 C2 93 A3 2A 81 20 B0 13 D6 26 82 43
34 0F B0 13 6C 27 B0 13 FE 27 6D 43 5C 43 B0 13
B4 26 6D 43 6C 43 B0 13 B4 26 6D 43 B0 13 26 28
5D 43 B0 13 32 28 D2 43 88 29 D2 43 9D 2A B0 13
CC 24 5C 93 3D 20 E2 43 9D 2A 4D 4B 5C 43 B0 13
B4 26 4D 4B 6C 43 B0 13 B4 26 4D 4B 4C 4B B0 13
B4 26 B0 13 D0 1F 92 92 94 2A 96 2A 03 28 C2 93
A3 2A 26 20 B0 13 B8 20 5C 93 17 20 F2 90 64 00
A0 2A 0A 2C 4F 43 6E 43 5C 42 A0 2A 0D 43 B0 13
84 24 0D 4C 5C 43 07 3C B0 13 12 28 B0 13 30 28
3D 40 6F 1E 6C 43 B0 13 78 25 F2 90 20 00 9D 2A
07 24 92 92 94 2A 96 2A D6 2B C2 93 A3 2A DA 27
6D 42 5C 43 B0 13 B4 26 6D 42 6C 43 B0 13 B4 26
6D 42 B0 13 26 28 B0 13 30 28 C2 43 88 29 92 92
94 2A 96 2A 07 28 C2 93 A3 2A 04 24 B2 40 04 A5
20 01 0C 3C 4A 93 08 20 B0 13 12 28 3D 40 76 1E
6C 43 B0 13 78 25 02 3C 7A 53 7C 23 1A 17 10 01
B0 13 A4 20 B2 40 00 A5 44 01 B0 13 A4 20 B2 40
06 A5 40 01 C2 43 E0 FF B0 13 A4 20 B2 40 10 A5
44 01 10 01 3B 15 82 93 38 0F B2 C0 00 02 32 0F
E2 93 9E 2A 32 20 3E 40 02 01 0D 43 3C 40 90 29
B0 13 92 27 7A 40 3B 00 B0 13 7C 20 4C 93 25 24
7C 40 3F 00 B0 13 3C 26 C2 4C 90 29 39 40 91 29
6C 53 C2 4C 9C 2A 7B 90 41 00 05 28 B0 13 42 27
B0 13 D6 27 12 3C E2 93 9C 2A 0B 28 B0 13 7C 20
6B 93 F9 2B B0 13 6E 20 19 53 F2 53 9C 2A 7B 53
F7 3F B0 13 6E 20 D2 43 9F 2A 38 17 10 01 7C 40
3F 00 B0 13 3C 26 C9 4C 00 00 10 01 4C 4A B0 13
3C 26 4B 4C 48 4B 4C 4A B0 13 3C 26 4B 4C 48 9C
F9 23 10 01 B0 13 A4 20 8C 4D 00 00 B0 13 A4 20
5C 43 10 01 92 B3 44 01 FD 2F 10 01 B0 13 A4 20
CC 4D 00 00 F3 3F 03 43 1B 15 4A 43 D2 53 A2 2A
F2 90 05 00 A2 2A 05 28 F2 40 20 00 9D 2A 4C 43
5F 3C B0 13 0E 26 3B 40 96 2A D2 93 9F 2A 03 24
C2 93 A3 2A 4C 20 D2 93 9F 2A 51 20 C2 43 9F 2A
5F 42 90 29 5F 4F 92 29 7F F0 80 00 D2 92 A1 2A
92 29 45 20 5E 42 93 29 C2 93 A3 2A 14 20 4F 93
10 24 C2 43 A2 2A 5F 42 94 29 47 18 0F 5F 0E 5F
82 4E 94 2A 3D 43 5C 43 B0 13 42 25 D2 43 A3 2A
2E 3C 3D 43 29 3C 4F 93 26 24 5F 42 94 29 47 18
0E 5E 0F 5E 2F 9B 1B 20 B0 13 9A 22 5C 93 1B 20
C2 43 A2 2A 2D 4B 5C 43 B0 13 42 25 92 53 96 2A
2C 4B 5C 06 0F 4C 5C 0A 0F 5C 0C 5C 0C 5F 1E 42
94 2A B0 13 F8 26 C2 4C A0 2A 5A 43 08 3C 2D 4B
3D 53 5C 43 02 3C 2D 4B 4C 43 B0 13 42 25 4C 4A
1A 17 10 01 1B 15 0B 4C 4A 4D B0 13 42 27 4E 4A
0D 4B 7C 40 7F 00 B0 13 DE 25 6A 42 07 3C 3C 40
0F 00 B0 13 10 27 B0 13 08 28 7A 53 7C 40 34 00
B0 13 1A 22 A2 B3 30 0F FD 2B 92 C3 32 0F 7C 40
35 00 B0 13 1A 22 3C 40 19 00 B0 13 10 27 B0 13
08 28 92 B3 32 0F 0A 28 92 C3 32 0F 92 B3 30 0F
FD 2B 7C 40 3B 00 B0 13 1A 22 0D 3C 7C 40 36 00
B0 13 1A 22 7C B0 70 00 F9 23 7C 40 3A 00 B0 13
1A 22 4A 93 CC 23 1A 17 10 01 3B 15 4B 4C 4C 43
4E 4B 7E 50 CF 00 7B 90 BD 00 03 24 7E 90 0C 00
32 2C 08 42 32 C2 03 43 B2 C0 40 00 02 0F B0 13
F4 27 7E 90 0C 00 22 2C B0 13 3C 26 4A 4C 7D 40
29 00 4C 43 B0 13 92 26 C2 4B 11 0F A2 B2 30 0F
10 28 7B 90 32 00 0D 24 7B 90 39 00 0A 24 7B 90
38 00 07 24 A2 B2 30 0F FD 2F 3F 40 C1 0C 3F 53
FE 2F 4D 4A 4C 43 B0 13 92 26 02 3C C2 4B 11 0F
5C 42 21 0F 02 48 38 17 10 01 2A 15 5C 43 5A 42
90 29 3A 50 FB FF 7D 40 06 00 D2 93 95 29 0B 20
5E 42 96 29 47 18 0E 5E 5F 42 97 29 0E 5F 82 4E
92 2A 2A 83 7D 42 B0 13 E6 27 0A 93 1A 24 1C 42
92 2A 3C 90 00 80 09 28 08 4C 09 43 08 5A 09 63
19 93 05 28 02 20 18 93 02 28 4C 43 0A 3C 4E 4D
3E 50 90 29 4D 4A B0 13 DA 23 5C 93 02 20 82 5A
92 2A B2 40 00 A5 40 01 B2 40 10 A5 44 01 28 17
10 01 3B 15 4F 4C 6F 82 7F 90 10 00 31 2C 4C 4C
0F 4C 0F 5F 18 4F 52 29 5B 4C 90 1D 4F 4D 7F 50
D0 00 7F 90 2B 00 04 2C 4D 4D 5A 4D 35 1D 06 3C
7D 90 2D 00 02 24 4A 43 01 3C 6A 43 7C 90 0B 00
11 28 4F 4A 43 19 4F 10 43 18 4A 5A 4A DF 7C 90
0B 00 08 20 7D 90 31 00 03 24 7D 90 4C 00 02 20
7A 40 80 00 4F 4E 4E 4B 4D 4A 0C 48 B0 13 30 24
38 17 10 01 F2 D0 03 00 4A 02 B2 F0 3E FF 6C 01
B2 D0 0C 00 6C 01 82 43 66 01 B2 40 44 00 68 01
32 D0 40 00 82 43 60 01 B2 40 50 00 62 01 B2 40
6E 11 64 01 32 C0 40 00 3F 40 22 F4 03 43 0E 43
3F 53 3E 63 FD 2F B2 F0 F0 FF 6E 01 A2 C3 02 01
A2 B3 02 01 F8 2F 80 00 68 26 5B 15 08 4C 09 4E
5C 43 0A 48 0B 43 0E 48 0F 43 46 4D 0A 56 0B 63
02 3C 1E 53 0F 63 0F 9B 03 28 18 20 0E 9A 16 2C
0C 4E 58 B3 08 20 06 4A 07 4B 36 53 37 63 0E 96
06 20 0F 97 04 20 7D 49 B0 13 AC 20 05 3C 3D 49
B0 13 94 20 1E 53 0F 63 5C 93 E3 27 56 17 10 01
7E E3 5F 93 05 20 6E FC 4E DD CC 4E 00 00 10 01
4F 93 03 20 CC FE 00 00 10 01 6F 93 09 20 CC FE
00 00 CC FE 20 00 CC DD 00 00 CC DD 20 00 10 01
7F 90 03 00 08 20 4F 4E 6F FC 4F DD CC 4F 00 00
CC FE 20 00 10 01 6F 92 04 20 CC FE 00 00 CC FE
20 00 10 01 3B 15 0A 4C 0B 4D 48 4E 39 40 98 2A
2E 43 3D 40 62 1D 0C 49 B0 13 A4 27 48 93 13 24
78 90 03 00 10 2C 0B 93 0E 20 3A 90 64 00 0B 2C
4E 48 4D 48 3D E3 1D 53 0A 5A 0D 5A 3D 50 A6 1D
0C 49 B0 13 A4 27 0C 49 38 17 10 01 0A 12 4A 43
7D 42 3C 40 7A 29 B0 13 94 21 B0 13 0E 26 D2 93
9F 2A 10 20 C2 43 9F 2A D2 93 93 29 05 20 5F 42
90 29 CF 93 92 29 02 38 4C 43 05 3C D2 42 92 29
A1 2A 5A 43 4C 4A 3A 41 10 01 B2 40 80 5A 5C 01
32 C2 03 43 B0 13 84 23 B0 13 FE 27 0F 3C 3C 40
33 73 B0 13 10 27 B0 13 08 28 4E 4F 7F 53 4E 93
F6 23 B0 13 BA 1E B2 40 04 A5 20 01 6F 42 F5 3F
03 43 4E 4C 3C 40 09 00 B0 13 10 27 B0 13 08 28
D2 42 A1 2A 83 29 C2 4E 85 29 0F 4D 47 19 0F 10
7F F0 7F 00 C2 4F 86 29 C2 4D 87 29 7D 40 06 00
3C 40 82 29 80 00 94 21 3B 15 0A 4D 6C 93 05 20
7B 40 0B 00 78 40 06 00 03 3C 7B 40 06 00 68 43
49 43 09 3C 5E 43 0F 4A 0F 59 6D 4F 4C 4B 4C 59
B0 13 12 23 59 53 49 98 F5 2B 38 17 10 01 21 83
82 43 32 0F 7C 40 30 00 B0 13 1A 22 81 43 00 00
04 3C 2F 41 1F 53 81 4F 00 00 B1 90 64 00 00 00
F8 2B B0 13 C6 27 82 43 06 0F 21 53 10 01 0A 12
0A 42 B0 13 58 27 6F 4D 0C 5F 82 4C 10 0F 5F 43
07 3C B0 13 1C 28 0C 4D 0C 5F E2 4C 10 0F 5F 53
4F 9E F7 2B C2 93 20 0F 02 4A 3A 41 10 01 B0 13
D6 27 3C 40 00 40 B0 13 10 27 06 3C B2 B0 00 02
32 0F 02 28 B0 13 F4 1F 92 B3 44 03 03 2C D2 93
9F 2A F4 23 B0 13 B6 27 80 00 42 27 0F 42 32 C2
03 43 B0 13 F4 27 7C 90 2F 00 03 28 7C 90 3E 00
03 20 7C D0 80 00 02 3C 7C D0 C0 00 C2 4C 13 0F
5C 42 20 0F 02 4F 10 01 B2 D0 06 00 06 0A B2 40
1D 7B 00 0A B2 40 ED 00 04 0A F2 D0 E0 00 4A 02
F2 D0 E0 00 44 02 B2 43 0A 0A B2 40 FF 00 0C 0A
10 01 21 83 0E 42 B0 13 58 27 4D 4D 0C 5D 82 4C
10 0F B0 13 1C 28 5F 42 20 0F 81 4F 00 00 02 4E
21 53 10 01 0A 12 7C 90 14 00 0B 2C 4C 4C 5A 4C
90 1D 4F 4D 4E 4A 4D 4A 0C 5C 1C 4C 52 29 B0 13
30 24 3A 41 10 01 C2 43 88 29 C2 43 A0 2A 82 43
96 2A 82 43 94 2A C2 43 A2 2A C2 43 A3 2A 82 43
32 0F 10 01 7C F3 7E F3 0F 4E 0D 4C 0E 43 1C 43
0D 5D 0E 6E 0E 9F 01 28 0E 8F 0C 6C F9 2B 10 01
3C 90 00 80 02 28 3C 40 FF 7F 82 4C 54 03 92 C3
44 03 B2 D0 24 01 40 03 10 01 0A 12 21 83 0A 4C
81 4A 00 00 0D 41 0D 53 5C 43 B0 13 44 28 F8 3F
03 43 D2 43 9E 2A B0 13 C6 27 7C 40 3A 00 B0 13
1A 22 82 43 32 0F 10 01 32 C2 03 43 B0 13 F4 27
4C 4C 3C D0 40 00 47 18 0C 5C 10 01 3D 40 58 1D
5C 43 B0 13 78 25 3D 40 5B 1D 6C 43 80 00 78 25
0F 4C 0F 5D 03 3C CC 43 00 00 1C 53 0C 9F FB 23
10 01 0F 4C 04 3C CF 4D 00 00 1F 53 3E 53 0E 93
FA 23 10 01 0F 4C 04 3C FF 4D 00 00 1F 53 3E 53
0E 93 FA 23 10 01 92 C3 44 03 B2 F0 CF FF 40 03
82 43 50 03 10 01 7C 40 36 00 B0 13 1A 22 7C B0
70 00 F9 23 10 01 82 43 32 0F E2 43 9E 2A 7C 40
34 00 80 00 1A 22 B2 40 00 A5 44 01 B2 40 40 A5
40 01 10 01 B2 B0 10 00 02 0F FC 2B 10 01 3D 40
7D 1E 6C 43 80 00 78 25 92 B3 44 03 FD 2B 80 00
B6 27 3D 40 6C 1E 5C 43 80 00 78 25 B2 B0 20 00
02 0F FC 2B 10 01 4C 4B B0 13 B4 26 80 00 AE 25
4D 43 4C 43 80 00 B4 26 80 00 2A 27 80 00 38 28
80 00 A4 27 10 01 
@FFFE
30 1D 
q""")
        data = CBMdata()
        print("Reading firmware file")
        data.importtxt( txtdata )
        if opt.settime and not data.split_flash_time():
            print("Firmware has no flash time block (older firmware), time will not be set")

        input("Hit enter to start update process. (or Ctrl+C to exit)")

        print("Ready to update. Set your watch in  rfbsl \"open\" mode.")
        self.transmitburst( updater )
        print("Sending new firmware..")
        self.transmitburst( data )
        time.sleep( 1 )
        print("Done!")

###################################################################################################
# main

from optparse import OptionParser

usage = """
       %prog [options] rfbsl|prg|sync|info|range|click|accel|wbsltest [<arguments> ...]

       %prog [options] rfbsl <firmware file>
       prg   = rfbsl followed by sync
       %prog [options] prg <firmware file> [temperature] [altitude]

       radio functions of the watch (RADIO), over the protocol of the
       watch firmware (-P, default taken from config.h):
       %prog [options] sync [events.txt]          RADIO > SYNC
       %prog [options] range [seconds]            RADIO > RANGE (seconds
                                                  between packets, WBSL)
       %prog [options] info [file]                RADIO > INFO: sends what is
                                                  written into the file, one
                                                  message per line (default
                                                  info.txt next to config.h,
                                                  log info.log)
       %prog [options] click [UP DOWN NUM]        RADIO > CLICK (SimpliciTI),
                                                  xdotool key names, default
                                                  Prior Next F5

       accel = read accelerometer data
       %prog [options] wbsltest [ping|<bytes>]    WBSL debug module"""
parser = OptionParser( usage=usage, version="%prog "+version )
parser.add_option( "-d", "--device", dest="device", metavar="DEVICE",
        help="specify USB device of Base Module, will guess if ommited" )
parser.add_option( "-n", "--noreset", action="store_false", dest="reset", default=True,
        help="skip Base Module reset, for resuming streaming etc." )
parser.add_option( "-r", "--raw", action="store_true", dest="raw", default=False,
        help="output raw sensor data" )
parser.add_option( "-v", "--verbose", action="store_true", dest="verbose", default=False,
        help="show CBM communication" )
parser.add_option( "-T", "--no-time", action="store_false", dest="settime", default=True,
        help="rfbsl: do not set the watch time to the computer's local time" )
parser.add_option( "--time-offset", type="int", dest="time_offset", default=1, metavar="SECONDS",
        help="rfbsl: seconds added to the time sent, to cover the watch's reboot (default 1)" )

parser.add_option( "-P", "--protocol", dest="protocol", choices=[ "smpl", "wbsl" ],
        help="radio functions: smpl (TI's SimpliciTI) or wbsl (radio flashing protocol); default from config.h" )

(opt, args) = parser.parse_args()

def radio_protocol():
    """The protocol of the radio functions: -P, else as config.h has it
    (CONFIG_MOD_RADIO_SMPL), else smpl."""
    if opt.protocol:
        return opt.protocol
    path = os.path.join( os.path.dirname( os.path.abspath( __file__ ) ), "..", "config.h" )
    try:
        with open( path ) as f:
            lines = [ l.strip() for l in f ]
    except OSError:
        return "smpl"
    if "#define CONFIG_MOD_RADIO" not in lines:
        return "smpl"
    return "smpl" if "#define CONFIG_MOD_RADIO_SMPL" in lines else "wbsl"

def need_smpl( what ):
    if radio_protocol() != "smpl":
        print("ERROR: %s works only with the SimpliciTI set (-P smpl); the firmware uses the radio flashing protocol" % what, file=sys.stderr)
        sys.exit( 5 )

#Command must be given
if len( args ) == 0:
    print("ERROR: you must specify a command", file=sys.stderr)
    parser.print_help()
    sys.exit( 5 )

#If no device option given, try to guess
if not opt.device:
    device_guess = ["/dev/ttyACM0", "/dev/ttyUSB0", "/dev/cu.usbmodem001"]
    for path in device_guess:
        if os.path.exists( path ):
            opt.device = path
            break
#Check for device
if (not opt.device) or (not os.path.exists( opt.device )):
    print("ERROR: no Base Module device found, please specify as option", file=sys.stderr)
    sys.exit( 6 )

command = args[0]
if command == "rfbsl":
    if len( args ) < 2:
            print("ERROR: rfbsl requires file name as argument", file=sys.stderr)
            sys.exit( 5 )
    file = args[1]
    if not os.path.isfile( file ):
        print("ERROR: cannot open", file, file=sys.stderr)
        sys.exit( 7 )
    bm = CBM( opt.device )
    bm.wbsl_download( file )
elif command == "sync":
    events = None
    temp = 0
    alt = 0
    if len(args) >= 2 and not args[1].isdigit():
        events = args[1]
        if not os.path.isfile( events ):
            print("ERROR: cannot open", events, file=sys.stderr)
            sys.exit( 7 )
    else:
        if len(args) >= 2:
            temp = int(args[1])
        if len(args) == 3 and args[2].isdigit():
            alt = int(args[2])
    bm = CBM( opt.device )
    if radio_protocol() == "smpl":
        bm.spl_sync(celsius=temp, meters=alt, events=events)
    else:
        bm.wbsl_sync( events )
elif command == "prg":
    if len( args ) < 2:
            print("ERROR: prg requires file name as argument", file=sys.stderr)
            sys.exit( 5 )
    file = args[1]
    if not os.path.isfile( file ):
        print("ERROR: cannot open", file, file=sys.stderr)
        sys.exit( 7 )
    temp = 0
    alt = 0
    if len(args) >= 3 and args[2].isdigit():
        temp = int(args[2])
    if len(args) == 4  and args[3].isdigit():
        alt = int(args[3])
    bm = CBM( opt.device )
    bm.wbsl_download( file )
    if radio_protocol() == "smpl":
        bm.spl_sync(celsius=temp, meters=alt)
    else:
        bm.wbsl_sync()
elif command == "range":
    bm = CBM( opt.device )
    if radio_protocol() == "smpl":
        bm.spl_range()
    else:
        bm.wbsl_range( float( args[1] ) if len( args ) >= 2 else 0.1 )
elif command in ( "info", "page" ):
    root = os.path.join( os.path.dirname( os.path.abspath( __file__ ) ), ".." )
    path = args[1] if len( args ) >= 2 else os.path.join( root, "info.txt" )
    log = os.path.splitext( path )[0] + ".log"
    if not os.path.exists( path ):
        open( path, "w" ).close()
    bm = CBM( opt.device )
    bm.page_watch( path, log, radio_protocol() )
elif command in ( "click", "keys" ):
    need_smpl( "click" )
    keys = args[1:4] if len( args ) >= 4 else [ "Prior", "Next", "F5" ]
    bm = CBM( opt.device )
    bm.spl_keys( keys )
elif command == "wbsltest":
    bm = CBM( opt.device )
    if len( args ) >= 2 and args[1] == "ping":
        bm.wbsl_ping()
    else:
        bm.wbsl_test( int( args[1] ) if len( args ) >= 2 else 300 )
elif command == "accel":
        bm = CBM( opt.device )
        bm.spl_start()
        while True:
                data = bm.spl_getaccel()
                if data[0]:
                        print(str( data[1] ) + " " + str( data[2] ) + " " + str( data[3] ))
else:
    print("ERROR: invalid command:", command, file=sys.stderr)
    sys.exit( 4 )

