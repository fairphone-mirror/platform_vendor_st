package com.android.se.apdu_gate;

import android.content.Context;
import android.nfc.INfcAdapterExtras;
import android.nfc.NfcAdapter;
import android.os.Binder;
import android.os.Bundle;
import android.os.RemoteException;
import android.util.Log;
import com.android.se.internal.ByteArrayConverter;
import java.io.IOException;
import java.util.NoSuchElementException;

public class eSETerminal {

    private static final String TAG = "SecureElement-eSETerminal";

    private static final boolean DBG = true;

    private INfcAdapterExtras ex = null;
    private Binder binder = new Binder();
    private Context mContext;

    protected byte[] mSelectResponse;

    public eSETerminal(Context context) {
        mContext = context;
    }

    public boolean isCardPresent() throws RemoteException {
        Log.d(TAG, "isCardPresent() START");
        // NfcAdapter adapter =  NfcAdapter.getDefaultAdapter(mContext);
        NfcAdapter adapter = NfcAdapter.getNfcAdapter(mContext);

        if (adapter == null) {
            Log.d(TAG, "isCardPresent() adapter null");
            throw new RemoteException("Cannot get NFC Default Adapter");
        }
        try {
            boolean result = adapter.isEnabled();
            Log.d(TAG, "isCardPresent() return:" + result);
            return result;
        } catch (Exception e) {
            Log.d(TAG, "isCardPresent() Exception");
            throw new RemoteException("isCardPresent() Exception");
        }
    }

    public void internalConnect() throws RemoteException {
        Log.d(TAG, "internalConnect() START");
        NfcAdapter adapter = NfcAdapter.getDefaultAdapter(mContext);
        if (adapter == null) {
            throw new RemoteException("No NfcAdapter Available");
        }

        ex = adapter.getNfcAdapterExtrasInterface();
        if (ex == null) {
            Log.e(TAG, "internalConnect() - Cannot get NFC Extra interface");
            throw new RemoteException("Cannot get NFC Extra interface");
        }
        try {
            Bundle b = ex.open("com.android.se", binder);
            if (b == null) {
                Log.d(TAG, "internalConnect got null bundle");
                throw new RemoteException("open SE failed");
            }
            int expType = b.getInt("e");
            if (expType != 0) {
                String expMsg = b.getString("m");
                Log.d(
                        TAG,
                        "internalConnect: Exception occur, type:"
                                + expType
                                + ", message:"
                                + expMsg);
                throw new RemoteException("open SE failed");
            }
        } catch (Exception e) {
            throw new RemoteException("open SE failed");
        }
    }

    public void internalDisconnect() throws RemoteException {
        Log.d(TAG, "internalDisconnect() START");
        if (null == ex) {
            throw new RemoteException("Cannot get NFC Extra interface");
        }
        Bundle b;
        try {
            b = ex.close("com.android.se", binder);
            if (b == null) {
                Log.d(TAG, "internalDisconnect got null bundle");
                throw new RemoteException("close SE failed");
            }
        } catch (Exception e) {
            throw new RemoteException("close SE failed");
        }
    }

    public int internalOpenLogicalChannel(byte[] aid, byte p2) throws IOException {
        if (DBG) {
            Log.d(
                    TAG,
                    "internalOpenLogicalChannel START, aid:"
                            + ByteArrayConverter.byteArrayToHexString(aid)
                            + ", p2:"
                            + p2);
        } else {
            Log.d(TAG, "internalOpenLogicalChannel START");
        }

        if (aid == null) {
            throw new NullPointerException("aid must not be null");
        }
        mSelectResponse = null;

        byte[] manageChannelCommand = new byte[] {0x00, 0x70, 0x00, 0x00, 0x01};
        byte[] rsp = transmit(manageChannelCommand);
        // 6881
        if ((rsp.length == 2) && ((rsp[0] == (byte) 0x68) && (rsp[1] == (byte) 0x81))) {
            throw new NoSuchElementException("OpenLogicalChannel() failed");
        }
        // 6A81
        if (rsp.length == 2 && (rsp[0] == (byte) 0x6A && rsp[1] == (byte) 0x81)) {
            return 0xFF;
        }
        // 64FF
        if (rsp.length == 2 && (rsp[0] == (byte) 0x64 && rsp[1] == (byte) 0xFF)) {
            throw new IOException("OpenLogicalChannel() failed");
        }
        // 6E00/6D00
        if (rsp.length == 2
                && ((rsp[0] == (byte) 0x6E && rsp[1] == (byte) 0x00)
                        || (rsp[0] == (byte) 0x6D && rsp[1] == (byte) 0x00))) {
            throw new UnsupportedOperationException("OpenLogicalChannel() failed");
        }

        if ((rsp.length >= 2)
                && (!(rsp[rsp.length - 2] == (byte) 0x90 && rsp[rsp.length - 1] == (byte) 0x00))) {
            Log.d(TAG, "internalOpenLogicalChannel ERROR 9000");
            return 0xFF;
        }

        int channelNumber = rsp[0] & 0xFF;

        byte[] selectCommand = new byte[aid.length + 6];
        selectCommand[0] = (byte) channelNumber;
        if (channelNumber > 3) {
            selectCommand[0] |= 0x40;
        }
        selectCommand[1] = (byte) 0xA4;
        selectCommand[2] = 0x04;
        selectCommand[4] = (byte) aid.length;
        System.arraycopy(aid, 0, selectCommand, 5, aid.length);

        mSelectResponse = transmit(selectCommand);

        if (mSelectResponse.length >= 2) {
            byte sw1 = mSelectResponse[mSelectResponse.length - 2];
            byte sw2 = mSelectResponse[mSelectResponse.length - 1];
            if (sw1 == (byte) 0x6A && sw2 == (byte) 0x86) {
                internalCloseLogicalChannel(channelNumber);
                throw new UnsupportedOperationException("OpenLogicalChannel() failed");
            } else if (sw1 == (byte) 0x64 && sw2 == (byte) 0xFF) {
                internalCloseLogicalChannel(channelNumber);
                throw new IOException("OpenLogicalChannel() failed");
            } else if ((sw1 == (byte) 0x67 && sw2 == (byte) 0x00)
                    || (sw1 == (byte) 0x6A && sw2 == (byte) 0x82)) {
                internalCloseLogicalChannel(channelNumber);
                throw new NoSuchElementException("OpenLogicalChannel() failed");
            }

            if (!(sw1 == (byte) 0x90 && sw2 == (byte) 0x00)) {
                internalCloseLogicalChannel(channelNumber);
                return 0xFF;
            }
        }

        Log.d(TAG, "internalOpenLogicalChannel return channelNumber:" + channelNumber);
        return channelNumber;
    }

    public void internalCloseLogicalChannel(int channelNumber) throws IOException {
        Log.d(TAG, "internalCloseLogicalChannel() START, channelNumber:" + channelNumber);
        if (channelNumber > 0) {
            byte cla = (byte) channelNumber;
            if (channelNumber > 3) {
                cla |= 0x40;
            }
            byte[] manageChannelClose = new byte[] {cla, 0x70, (byte) 0x80, (byte) channelNumber};
            transmit(manageChannelClose);
        }
    }

    public byte[] openBasicChannel(byte[] aid) throws IOException {
        if (DBG) {
            Log.d(
                    TAG,
                    "openBasicChannel() START, aid:"
                            + ByteArrayConverter.byteArrayToHexString(aid));
        } else {
            Log.d(TAG, "openBasicChannel() START");
        }

        if (aid == null) {
            // throw new NullPointerException("aid must not be null");
            return select();
        }

        try {
            byte[] selectResponse = select(aid);

            if (selectResponse.length >= 2) {
                byte sw1 = selectResponse[selectResponse.length - 2];
                byte sw2 = selectResponse[selectResponse.length - 1];
                if (sw1 == (byte) 0x6A && sw2 == (byte) 0x86) {
                    select();
                    throw new UnsupportedOperationException("OpenBasicChannel() failed");
                } else if (sw1 == (byte) 0x64 && sw2 == (byte) 0xFF) {
                    select();
                    throw new IOException("OpenBasicChannel() failed");
                } else if ((sw1 == (byte) 0x67 && sw2 == (byte) 0x00)
                        || (sw1 == (byte) 0x6A && sw2 == (byte) 0x82)) {
                    select();
                    throw new NoSuchElementException("OpenBasicChannel() failed");
                }

                if (!(sw1 == (byte) 0x90 && sw2 == (byte) 0x00)) {
                    select();
                    throw new IOException("OpenBasicChannel() failed");
                }
            }

            return selectResponse;
        } catch (IOException e) {
            throw e;
        }
    }

    public byte[] select() throws IOException {
        mSelectResponse = null;
        byte[] selectCommand = new byte[5];
        selectCommand[0] = 0x00;
        selectCommand[1] = (byte) 0xA4;
        selectCommand[2] = 0x04;
        selectCommand[3] = 0x00;
        selectCommand[4] = 0x00;
        try {
            mSelectResponse = transmit(selectCommand);
            return mSelectResponse.clone();
        } catch (Exception exp) {
            throw new IOException(exp.getMessage());
        }
    }

    public byte[] select(byte[] aid) throws IOException {
        if (DBG) {
            Log.d(TAG, "select() START, aid:" + ByteArrayConverter.byteArrayToHexString(aid));
        } else {
            Log.d(TAG, "select() START");
        }

        if (aid == null) {
            throw new IOException("aid must not be null");
        }
        mSelectResponse = null;
        byte[] selectCommand = new byte[aid.length + 6];
        selectCommand[0] = 0x00;
        selectCommand[1] = (byte) 0xA4;
        selectCommand[2] = 0x04;
        selectCommand[3] = 0x00;
        selectCommand[4] = (byte) aid.length;
        System.arraycopy(aid, 0, selectCommand, 5, aid.length);
        try {
            mSelectResponse = transmit(selectCommand);
            return mSelectResponse.clone();
        } catch (Exception e) {
            throw new IOException(e.getMessage());
        }
    }

    public synchronized byte[] transmit(byte[] cmd) throws IOException {
        byte[] command = cmd;
        byte[] rsp = null;

        rsp = internalTransmit(command);

        if (rsp.length >= 2) {
            int sw1 = rsp[rsp.length - 2] & 0xFF;
            // int sw2 = rsp[rsp.length - 1] & 0xFF;
            if (sw1 == 0x6C) {
                if (command.length == 4) {
                    // Bug found in CTS-testP2Value, when got a 6CXX return by sending a 4-bit
                    // command,
                    // need to add a bit XX to end of command to send
                    byte[] fixCmd = new byte[5];
                    System.arraycopy(command, 0, fixCmd, 0, cmd.length);
                    fixCmd[4] = rsp[rsp.length - 1];
                    rsp = internalTransmit(fixCmd);
                } else {
                    command[cmd.length - 1] = rsp[rsp.length - 1];
                    rsp = internalTransmit(command);
                }
            } else if (sw1 == 0x61) {
                byte[] getResponseCmd = new byte[] {command[0], (byte) 0xC0, 0x00, 0x00, 0x00};
                byte[] response = new byte[rsp.length - 2];
                System.arraycopy(rsp, 0, response, 0, rsp.length - 2);
                while (true) {
                    // Bug found in CTS-testTransmitApdu, case 4 command will return 61XX first
                    // without data
                    // need to send getResponseCmd start with channel number
                    getResponseCmd[0] = (byte) (getResponseCmd[0] & 0x03);
                    getResponseCmd[4] = rsp[rsp.length - 1];
                    rsp = internalTransmit(getResponseCmd);
                    if (rsp.length >= 2 && rsp[rsp.length - 2] == 0x61) {
                        response = appendResponse(response, rsp, rsp.length - 2);
                    } else {
                        response = appendResponse(response, rsp, rsp.length);
                        break;
                    }
                }
                rsp = response;
            } else if (rsp.length == 2 && sw1 == 0x63) {
                Log.e(TAG, "in the transmit... 0x63 XX");
            }
        }
        return rsp;
    }

    protected synchronized byte[] internalTransmit(byte[] cmd) throws IOException {
        if (DBG) {
            Log.d(
                    TAG,
                    "internalTransmit() START, cmd: "
                            + ByteArrayConverter.byteArrayToHexString(cmd));
        } else {
            Log.d(TAG, "internalTransmit() START");
        }
        try {
            if (null == ex) {
                throw new RemoteException("Cannot get NFC Extra interface");
            }
            Bundle b = ex.transceive("com.android.se", cmd);
            if (b == null) {
                Log.d(TAG, "transmit : exchange APDU failed - null Bundle");
                throw new IOException("Error in transmit()");
            }
            int expType = b.getInt("e");
            if (expType != 0) {
                String expMsg = b.getString("m");
                Log.d(
                        TAG,
                        "internalTransmit: Exception occur, type:"
                                + expType
                                + ", message:"
                                + expMsg);
                throw new IOException("Error in transmit()");
            } else {
                byte[] response = b.getByteArray("out");
                if (DBG) {
                    Log.d(
                            TAG,
                            "internalTransmit() RETURN: "
                                    + ByteArrayConverter.byteArrayToHexString(response));
                }
                if (response == null || response.length == 0) {
                    Log.d(TAG, "internalTransmit: ERROR response empty");
                    throw new IOException("Error in transmit()");
                }
                return response;
            }
        } catch (Exception e) {
            Log.d(
                    TAG,
                    "internalTransmit : exchange APDU failed - Exception occur, message:"
                            + e.getMessage());
            throw new IOException(e.getMessage());
        }
    }

    static byte[] appendResponse(byte[] r1, byte[] r2, int length) {
        byte[] rsp = new byte[r1.length + length];
        System.arraycopy(r1, 0, rsp, 0, r1.length);
        System.arraycopy(r2, 0, rsp, r1.length, length);
        return rsp;
    }

    public byte[] getSelectResponse() {
        return mSelectResponse.clone();
    }
}
