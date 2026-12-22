import { ESPLoader, Transport } from '../../vendor/esptool-js/bundle-0.6.0.js';

const CHIP_FAMILY = 'ESP32-C6';
const ESP32_S3_FAMILY = 'ESP32-S3';
const APPLICATION_OFFSET = 0x10000;
const SAFE_BAUDRATE = 115200;
const ESP32_C6_SPI_REG_BASE = 0x60003000;
const RESET_ASSERT_MS = 120;
const RESET_BOOT_WAIT_MS = 800;
const DISPLAY_LAYOUT_MAGIC = 'MOTDISPLAYLAYOUT';
const LONG_UPDATE_TARGET = 'lilygo-t-display-s3-long-update';
const LONG_PILOT_FACTORY_TARGET = 'lilygo-t-display-s3-long-pilot-factory';
const TARGETS = {
  'nanoesp32c6-n16': {
    chipFamily: CHIP_FAMILY,
    flashSizeBytes: 16 * 1024 * 1024,
    flashSizeLabel: '16MB',
    offset: APPLICATION_OFFSET,
    installMode: 'application-update',
    usbIds: [[0x1a86, 0x55d3]]
  },
  'xiao-esp32c6': {
    chipFamily: CHIP_FAMILY,
    flashSizeBytes: 4 * 1024 * 1024,
    flashSizeLabel: '4MB',
    offset: APPLICATION_OFFSET,
    installMode: 'application-update',
    usbIds: [[0x2886, 0x0046], [0x303a, 0x1001]]
  },
  'waveshare-esp32-c6-lcd-128-b': {
    chipFamily: CHIP_FAMILY,
    flashSizeBytes: 16 * 1024 * 1024,
    flashSizeLabel: '16MB',
    offset: 0,
    installMode: 'factory-install',
    boardModel: 'Waveshare ESP32-C6-LCD-1.28-B (SKU 35451)',
    usbIds: [[0x303a, 0x1001]]
  },
  'waveshare-esp32-c6-lcd-128-b-update': {
    chipFamily: CHIP_FAMILY,
    flashSizeBytes: 16 * 1024 * 1024,
    flashSizeLabel: '16MB',
    offset: APPLICATION_OFFSET,
    installMode: 'application-update',
    boardModel: 'Waveshare ESP32-C6-LCD-1.28-B (SKU 35451)',
    requiresLayoutMarker: true,
    usbIds: [[0x303a, 0x1001]]
  },
  'lilygo-t-display-s3-long': {
    chipFamily: ESP32_S3_FAMILY,
    flashSizeBytes: 16 * 1024 * 1024,
    flashSizeLabel: '16MB',
    offset: 0,
    installMode: 'factory-install',
    boardModel: 'LILYGO T-Display-S3 Long (3.4-inch, 16 MB)',
    requiresModelConfirmation: true,
    usbIds: [[0x303a, 0x1001]]
  },
  [LONG_UPDATE_TARGET]: {
    chipFamily: ESP32_S3_FAMILY,
    flashSizeBytes: 16 * 1024 * 1024,
    flashSizeLabel: '16MB',
    offset: APPLICATION_OFFSET,
    installMode: 'application-update',
    boardModel: 'LILYGO T-Display-S3 Long (3.4-inch, 16 MB)',
    requiresModelConfirmation: true,
    usbIds: [[0x303a, 0x1001]]
  },
  'waveshare-esp32-s3-touch-lcd-185c-v2': {
    chipFamily: ESP32_S3_FAMILY,
    flashSizeBytes: 16 * 1024 * 1024,
    flashSizeLabel: '16MB',
    offset: 0,
    installMode: 'factory-install',
    boardModel: 'Waveshare ESP32-S3-Touch-LCD-1.85C V2 (360x360, 16 MB)',
    usbIds: [[0x303a, 0x1001]]
  }
};
const USB_FILTERS = Object.values(TARGETS).flatMap(profile =>
  profile.usbIds.map(([usbVendorId, usbProductId]) => ({ usbVendorId, usbProductId }))
);

function targetProfile(release) {
  const target = String(release?.target || '');
  return TARGETS[target === LONG_PILOT_FACTORY_TARGET ? 'lilygo-t-display-s3-long' : target] || null;
}

function installEsp32C6RomCompatibility(loader) {
  // esptool-js 0.6.0 omits the encrypted-write argument for ESP32-C6 ROM.
  // Current official esptool sends this fifth uint32 for every post-ESP32 ROM,
  // while the older bundled stub still expects its historical 16-byte request.
  loader.flashDeflBegin = async function flashDeflBegin(size, compressedSize, offset) {
    const compressedBlocks = Math.floor(
      (compressedSize + this.FLASH_WRITE_SIZE - 1) / this.FLASH_WRITE_SIZE
    );
    const eraseBlocks = Math.floor((size + this.FLASH_WRITE_SIZE - 1) / this.FLASH_WRITE_SIZE);
    const writeSize = this.IS_STUB ? size : eraseBlocks * this.FLASH_WRITE_SIZE;
    const timeout = this.IS_STUB
      ? this.DEFAULT_TIMEOUT
      : this.timeoutPerMb(this.ERASE_REGION_TIMEOUT_PER_MB, writeSize);
    this.info(`Compressed ${size} bytes to ${compressedSize}...`);
    let packet = this._appendArray(
      this._intToByteArray(writeSize),
      this._intToByteArray(compressedBlocks)
    );
    packet = this._appendArray(packet, this._intToByteArray(this.FLASH_WRITE_SIZE));
    packet = this._appendArray(packet, this._intToByteArray(offset));
    if (!this.IS_STUB) {
      packet = this._appendArray(packet, this._intToByteArray(0));
    }
    await this.checkCommand(
      'enter compressed flash mode',
      this.ESP_FLASH_DEFL_BEGIN,
      packet,
      undefined,
      undefined,
      timeout
    );
    return compressedBlocks;
  };
}

function assertRelease(release) {
  const profile = targetProfile(release);
  if (!release || !profile || release.chipFamily !== profile.chipFamily
      || Number(release.flashSizeBytes) !== profile.flashSizeBytes
      || Number(release.offset) !== profile.offset
      || release.installMode !== profile.installMode
      || (profile.boardModel && release.boardModel !== profile.boardModel)
      || !Number.isSafeInteger(Number(release.size)) || Number(release.size) <= 0
      || !/^[a-f0-9]{64}$/.test(String(release.sha256 || ''))
      || release.factoryErase !== false) {
    throw new Error('Die freigegebene Firmware ist nicht mit diesem Web-Flasher-Ziel kompatibel.');
  }
  if (profile.offset + Number(release.size) > profile.flashSizeBytes) {
    throw new Error('Die freigegebene Firmware passt nicht in den vorgesehenen Flash-Bereich.');
  }
  if (profile.requiresLayoutMarker) {
    const marker = release.requiredLayoutMarker;
    if (!marker || Number(marker.offset) !== 0x8c00 || Number(marker.size) !== 128
        || Number(marker.schemaVersion) !== 1
        || marker.target !== 'waveshare-esp32-c6-lcd-128-b'
        || !/^[a-f0-9]{64}$/.test(String(marker.sha256 || ''))
        || Number(marker.partitionTableOffset) !== 0x8000
        || Number(marker.partitionTableSize) !== 0xc00
        || !/^[a-f0-9]{64}$/.test(String(marker.partitionTableSha256 || ''))) {
      throw new Error('Die Display-Layoutfreigabe fehlt oder ist ungültig. Es wurde nichts geschrieben.');
    }
  }
  return release;
}

function releasesMatch(left, right) {
  return ['target', 'version', 'chipFamily', 'flashSizeBytes', 'offset', 'size', 'sha256',
    'factoryErase', 'installMode', 'boardModel']
    .every(key => left?.[key] === right?.[key])
    && JSON.stringify(left?.requiredLayoutMarker || null)
      === JSON.stringify(right?.requiredLayoutMarker || null);
}

async function sha256Hex(bytes) {
  const digest = await crypto.subtle.digest('SHA-256', bytes);
  return Array.from(new Uint8Array(digest), byte => byte.toString(16).padStart(2, '0')).join('');
}

// ESP-IDF stores CRC32 of ota_seq with UINT32_MAX as the seed.
function otaSequenceCrc(bytes) {
  let crc = 0;
  for (const byte of bytes) {
    crc ^= byte;
    for (let bit = 0; bit < 8; bit++)
      crc = (crc >>> 1) ^ ((crc & 1) ? 0xedb88320 : 0);
  }
  return (~crc) >>> 0;
}

export async function resolveLongUpgradeOffset(loader, imageSize) {
  const read = async (address, length) => {
    const bytes = new Uint8Array(await loader.readFlash(address, length));
    if (bytes.length !== length) throw new Error('Unvollständiger Flash-Lesevorgang.');
    return bytes;
  };
  const partitions = await read(0x8000, 0xc00);
  if (await sha256Hex(partitions) !== 'bd0f7954aca2ef7d925ee21aaa1f3dc8822d1d6ce5cbbd26a135e5886bfff6ce'
      || !Number.isSafeInteger(imageSize) || imageSize <= 0 || imageSize > 0x640000) {
    throw new Error('S3-Long-Partitionstabelle oder Image-Grösse passt nicht; nichts geschrieben.');
  }
  const ota = await read(0xe000, 0x2000);
  const entries = [0, 0x1000].map(offset => {
    const row = ota.subarray(offset, offset + 32);
    if (row.every(byte => byte === 0xff)) return null;
    const view = new DataView(row.buffer, row.byteOffset, row.byteLength);
    const seq = view.getUint32(0, true), state = view.getUint32(24, true);
    if (!seq || seq === 0xffffffff ||
        view.getUint32(28, true) !== otaSequenceCrc(row.subarray(0, 4)))
      throw new Error('OTA-Slot-Auswahl ungültig; nichts geschrieben.');
    if (state === 3 || state === 4) return null; // invalid / aborted
    if (state !== 2 && state !== 0xffffffff)
      throw new Error('OTA-Start noch nicht bestätigt; nichts geschrieben.');
    return seq;
  });
  const seq = Math.max(0, ...entries.filter(value => value !== null));
  if (!seq && !ota.every(byte => byte === 0xff))
    throw new Error('Kein bestätigter OTA-Slot; nichts geschrieben.');
  const offset = seq && (seq - 1) % 2 ? 0x650000 : 0x10000;
  // Exact production predecessor used for this pilot. A shared S3 partition
  // layout alone is not a board identity.
  const app = await read(offset, 2114240);
  if (await sha256Hex(app) !== '9867e1c249e20d901bc55c0536dca1041d51fef9a2547b8770a9a94e45654caa')
    throw new Error('Freigegebener S3-Long-Ausgangsstand 1.0.6 nicht gefunden; nichts geschrieben.');
  loader.info(`S3 Long 1.0.6 verified; active application slot 0x${offset.toString(16)}`);
  return offset;
}

function bytesToHex(bytes) {
  return Array.from(bytes, byte => byte.toString(16).padStart(2, '0')).join('');
}

export async function verifyDisplayLayout(loader, release) {
  const requirement = release.requiredLayoutMarker;
  const marker = new Uint8Array(await loader.readFlash(requirement.offset, requirement.size));
  if (marker.byteLength !== requirement.size
      || await sha256Hex(marker) !== requirement.sha256) {
    throw new Error('Dieses Display besitzt nicht die freigegebene MOT-Layoutkennung. Es wurde nichts geschrieben.');
  }
  const view = new DataView(marker.buffer, marker.byteOffset, marker.byteLength);
  const decoder = new TextDecoder('utf-8', { fatal: true });
  const magic = decoder.decode(marker.slice(0, 16));
  const schemaVersion = view.getUint32(16, true);
  const targetLength = marker[20];
  const target = decoder.decode(marker.slice(21, 21 + targetLength));
  const embeddedPartitionSha256 = bytesToHex(marker.slice(64, 96));
  const embeddedSelfSha256 = bytesToHex(marker.slice(96, 128));
  if (magic !== DISPLAY_LAYOUT_MAGIC || schemaVersion !== requirement.schemaVersion
      || targetLength < 1 || 21 + targetLength > 64 || target !== requirement.target
      || await sha256Hex(marker.slice(0, 96)) !== embeddedSelfSha256
      || embeddedPartitionSha256 !== requirement.partitionTableSha256) {
    throw new Error('Die MOT-Layoutkennung ist beschädigt oder inkompatibel. Es wurde nichts geschrieben.');
  }
  const partitions = new Uint8Array(await loader.readFlash(
    requirement.partitionTableOffset, requirement.partitionTableSize
  ));
  if (partitions.byteLength !== requirement.partitionTableSize
      || await sha256Hex(partitions) !== requirement.partitionTableSha256) {
    throw new Error('Die Partitionstabelle des Displays passt nicht zur Freigabe. Es wurde nichts geschrieben.');
  }
  loader.info('MOT Display layout marker and partition table verified');
}

async function resetToApplicationFirmware(activeTransport) {
  // esptool-js 0.6.0's hard reset only deasserts RTS. If RTS is already
  // inactive, the CH343-backed N16 receives no reset edge and can remain in the
  // flasher stub. Keep the boot strap released and pulse EN through RTS.
  await activeTransport.setDTR(false);
  await activeTransport.setRTS(true);
  await new Promise(resolve => setTimeout(resolve, RESET_ASSERT_MS));
  await activeTransport.setRTS(false);
  await new Promise(resolve => setTimeout(resolve, RESET_BOOT_WAIT_MS));
}

function connectionErrorMessage(error) {
  const detail = String(error?.message || error || '');
  if (/open|busy|claim|access denied|in use/i.test(detail)) {
    return 'Serielle Schnittstelle ist belegt. Bitte PlatformIO Device Monitor und andere serielle Konsolen schließen, den Adapter kurz aus- und wieder einstecken und erneut versuchen.';
  }
  if (/failed to connect|connect with the device|sync/i.test(detail)) {
    return 'Verbindung mit dem Adapter fehlgeschlagen. Bitte serielle Konsolen schließen, den Adapter kurz aus- und wieder einstecken und erneut versuchen.';
  }
  return detail || 'Adapterprüfung fehlgeschlagen.';
}

export function createWebFlasher({ onStatus, onProgress, onLog } = {}) {
  let transport = null;
  let loader = null;
  let selectedPort = null;
  let approvedRelease = null;
  let deviceInfo = null;
  let busy = false;
  let bootloaderSession = false;

  const status = (message, level = 'info') => onStatus?.(message, level);
  const log = message => onLog?.(String(message));
  const terminal = {
    clean() {},
    writeLine(data) { log(data); },
    write(data) { log(data); }
  };

  async function disconnect({ resetToApplication = true } = {}) {
    const currentTransport = transport;
    loader = null;
    transport = null;
    selectedPort = null;
    deviceInfo = null;
    if (resetToApplication && bootloaderSession && currentTransport) {
      try {
        await resetToApplicationFirmware(currentTransport);
      } catch (error) {
        console.warn('Adapter could not be reset to application firmware:', error);
      }
    }
    bootloaderSession = false;
    if (currentTransport) {
      try { await currentTransport.disconnect(); } catch (error) { console.debug('Serial disconnect:', error); }
    }
  }

  return {
    supported() {
      return Boolean(window.isSecureContext && navigator.serial && window.crypto?.subtle);
    },

    async connect(release) {
      if (busy) return null;
      if (!this.supported()) {
        throw new Error('Web Serial ist nicht verfügbar. Bitte Chrome oder Edge über HTTPS verwenden.');
      }
      busy = true;
      approvedRelease = assertRelease(release);
      await disconnect();
      try {
        status('USB-Gerät auswählen und Verbindung prüfen…');
        const port = await navigator.serial.requestPort({ filters: USB_FILTERS });
        const usb = port.getInfo?.() || {};
        const profile = targetProfile(approvedRelease);
        const usbMatchesTarget = profile.usbIds.some(
          ([vendorId, productId]) => usb.usbVendorId === vendorId && usb.usbProductId === productId
        );
        if (!usbMatchesTarget) {
          throw new Error('Nicht unterstützter USB-Adapter ausgewählt.');
        }
        // Selecting the Web Serial device must not open the port or toggle the
        // ESP32 boot/reset lines. The adapter therefore remains online until the
        // user explicitly confirms and starts the firmware update.
        selectedPort = port;
        deviceInfo = {
          target: approvedRelease.target,
          usbVendorId: usb.usbVendorId,
          usbProductId: usb.usbProductId
        };
        status(profile.installMode === 'factory-install'
          ? 'USB-Gerät ausgewählt. Das Display bleibt bis zum Start der Installation unverändert.'
          : (profile.requiresLayoutMarker || approvedRelease.target === LONG_UPDATE_TARGET)
            ? 'USB-Gerät ausgewählt. Das Display bleibt bis zum Start des Updates unverändert.'
            : 'USB-Gerät ausgewählt. Der Adapter bleibt bis zum Start des Updates im Normalbetrieb.', 'success');
        return deviceInfo;
      } catch (error) {
        await disconnect();
        const message = connectionErrorMessage(error);
        status(message, 'error');
        throw new Error(message, { cause: error });
      } finally {
        busy = false;
      }
    },

    async flash({ authorizeDownload, reportResult, modelConfirmed = false }) {
      if (busy) return;
      if (!selectedPort || !deviceInfo || !approvedRelease) {
        throw new Error('Bitte zuerst das USB-Gerät auswählen.');
      }
      if (targetProfile(approvedRelease).requiresModelConfirmation && modelConfirmed !== true) {
        throw new Error('Bitte die Gerätekennzeichnung des LILYGO T-Display-S3 Long bestätigen.');
      }
      busy = true;
      let operationId = '';
      try {
        status('Freigabe und Firmware werden geprüft…');
        const authorization = await authorizeDownload();
        operationId = String(authorization?.operationId || '');
        const release = assertRelease(authorization?.release);
        const profile = targetProfile(release);
        if (!operationId || !releasesMatch(approvedRelease, release)) {
          throw new Error('Die Firmware-Freigabe hat sich geändert. Bitte Seite neu laden.');
        }
        const response = await fetch(String(authorization.url || ''), { cache: 'no-store' });
        if (!response.ok) throw new Error(`Firmware-Download fehlgeschlagen (HTTP ${response.status}).`);
        const image = new Uint8Array(await response.arrayBuffer());
        if (image.byteLength !== Number(release.size)) {
          throw new Error('Die Firmware-Größe stimmt nicht mit der Freigabe überein.');
        }
        const actualSha256 = await sha256Hex(image);
        if (actualSha256 !== release.sha256) {
          throw new Error('Die Firmware-Prüfsumme stimmt nicht. Es wurde nichts geschrieben.');
        }
        status(profile.installMode === 'factory-install'
          ? 'Firmware geprüft. Das Display wird jetzt vollständig eingerichtet – USB nicht trennen.'
          : (profile.requiresLayoutMarker || release.target === LONG_UPDATE_TARGET)
            ? 'Firmware geprüft. Display-Layout wird jetzt kontrolliert – USB nicht trennen.'
            : 'Firmware geprüft. Adapter wird jetzt in den Update-Modus versetzt – USB nicht trennen.');
        transport = new Transport(selectedPort, false);
        // From detectChip() onward the adapter is intentionally offline. Keep
        // identification, flash checks and writing inside this one confirmed
        // operation so abandoning the earlier selection cannot strand it.
        loader = new ESPLoader({ transport, baudrate: SAFE_BAUDRATE, terminal });
        bootloaderSession = true;
        await loader.detectChip();
        const chipName = String(await loader.chip.getChipDescription(loader));
        loader.info(`Chip is ${chipName}`);
        loader.info(`Features: ${(await loader.chip.getChipFeatures(loader)).join(',')}`);
        loader.info(`Crystal is ${await loader.chip.getCrystalFreq(loader)}MHz`);
        loader.info(`MAC: ${await loader.chip.readMac(loader)}`);
        if (!chipName.toUpperCase().includes(profile.chipFamily)) {
          throw new Error(`Falscher Chip erkannt (${chipName || 'unbekannt'} statt ${profile.chipFamily}).`);
        }
        if (profile.chipFamily === CHIP_FAMILY) {
          loader.chip.SPI_REG_BASE = ESP32_C6_SPI_REG_BASE;
          installEsp32C6RomCompatibility(loader);
        }
        // Both supported ROM loaders need default SPI routing before the
        // first JEDEC read. C6-specific register fixes stay above.
        const spiAttachPacket = new Uint8Array(8);
        await loader.checkCommand('configure SPI flash pins', loader.ESP_SPI_ATTACH, spiAttachPacket);
        loader.info(`SPI flash attached (${profile.chipFamily} ROM)`);
        const flashId = await loader.readFlashId();
        if (flashId === 0 || flashId === 0xffffff) {
          throw new Error('Flash-Speicher konnte nicht ausgelesen werden. Die Verbindung ist nicht stabil; es wurde nichts geschrieben.');
        }
        const flashSize = loader.DETECTED_FLASH_SIZES[(flashId >>> 16) & 0xff];
        if (!flashSize) {
          throw new Error(`Unbekannter Flash-Speicher erkannt (ID 0x${flashId.toString(16)}).`);
        }
        const flashSizeBytes = loader.flashSizeBytes(flashSize);
        if (flashSizeBytes !== profile.flashSizeBytes) {
          throw new Error(`Falsche Flash-Größe erkannt (${flashSize || 'unbekannt'} statt ${profile.flashSizeLabel}).`);
        }
        await loader.runStub();
        const stubFlashId = await loader.readFlashId();
        if (stubFlashId !== flashId) {
          throw new Error('Flash-Speicher ist nach dem Start des Schreibprogramms nicht stabil erreichbar; es wurde nichts geschrieben.');
        }
        if (profile.requiresLayoutMarker) {
          await verifyDisplayLayout(loader, release);
        }
        loader.info(`${profile.chipFamily} flasher ready at 115200 baud`);
        deviceInfo = {
          chipName, flashSize,
          usbVendorId: deviceInfo.usbVendorId,
          usbProductId: deviceInfo.usbProductId
        };
        const longUpgrade = release.target === LONG_UPDATE_TARGET;
        const writeOffset = longUpgrade ? await resolveLongUpgradeOffset(loader, image.byteLength) : profile.offset;
        const isDisplay = profile.installMode === 'factory-install' || profile.requiresLayoutMarker || longUpgrade;
        status(`${isDisplay ? 'Display' : 'Adapter'} geprüft: ${chipName}, ${flashSize}. ${profile.installMode === 'factory-install' ? 'MOT Display wird installiert' : 'Update wird geschrieben'} – USB nicht trennen.`);
        await loader.writeFlash({
          fileArray: [{ data: image, address: writeOffset }],
          flashMode: 'keep',
          flashFreq: 'keep',
          flashSize: profile.flashSizeLabel,
          eraseAll: false,
          compress: true,
          reportProgress: (_fileIndex, written, total) => {
            onProgress?.(total > 0 ? Math.round((written / total) * 100) : 0);
          }
        });
        if (longUpgrade) {
          const written = new Uint8Array(await loader.readFlash(writeOffset, image.byteLength));
          if (written.byteLength !== image.byteLength || await sha256Hex(written) !== release.sha256)
            throw new Error('S3-Long-App nach dem Schreiben nicht verifiziert.');
          loader.info('S3 Long application SHA-256 verified');
        }
        onProgress?.(100);
        await resetToApplicationFirmware(transport);
        bootloaderSession = false;
        await reportResult(operationId, 'SUCCEEDED', approvedRelease.target);
        status(profile.installMode === 'factory-install'
          ? 'MOT Display wurde installiert und neu gestartet. Es sollte nun nach einem kompatiblen MOT-Adapter suchen.'
          : (profile.requiresLayoutMarker || longUpgrade)
            ? 'MOT Display wurde aktualisiert und neu gestartet. Die Kopplung mit dem MOT-Adapter bleibt erhalten.'
            : 'Update erfolgreich und WebFlash beendet. Der Neustart wurde ausgelöst. Falls der Adapter nach 60 Sekunden nicht wieder im Netzwerk ist, bitte die Stromversorgung kurz aus- und wieder einschalten.', 'success');
      } catch (error) {
        if (operationId) {
          try { await reportResult(operationId, 'FAILED', approvedRelease.target); } catch (reportError) {
            console.warn('Firmware failure audit could not be recorded:', reportError);
          }
        }
        status(error?.message || 'Firmware-Update fehlgeschlagen.', 'error');
        throw error;
      } finally {
        busy = false;
        await disconnect();
      }
    },

    disconnect,
    getDeviceInfo() { return deviceInfo; }
  };
}
