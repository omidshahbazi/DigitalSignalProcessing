#pragma once
#ifndef USB_DEVICE_PROFILE_H
#define USB_DEVICE_PROFILE_H

#include "DigitalSignalProcessing/Common.h"
#include "DigitalSignalProcessing/Gain.h"
#include "DigitalSignalProcessing/ExtendedDataTypes.h"

#define HANDLE_SUPPORTED_BIT_DEPTHS() \
	HANDLE_BIT_DEPTH(8) \
	HANDLE_BIT_DEPTH(16) \
	HANDLE_BIT_DEPTH(24) \
	HANDLE_BIT_DEPTH(32) \

// Maximum number of classes that can be registered in a profile.
static constexpr uint8_t MaxClassCount = 4;

// Defines standard packet sizes used for USB endpoints.
enum class PacketSizes : uint8_t
{
	PacketSizes8 = 8,   // 8 bytes packet size.
	PacketSizes16 = 16, // 16 bytes packet size.
	PacketSizes32 = 32, // 32 bytes packet size.
	PacketSizes64 = 64, // 64 bytes packet size.

	Max = PacketSizes64 // Maximum allowed packet size.
};

// Defines standard packet sizes used for USB endpoints.
enum class BitDepths : uint8_t
{
#define HANDLE_BIT_DEPTH(Value) BitDepths##Value = Value,

	HANDLE_SUPPORTED_BIT_DEPTHS()

#undef HANDLE_BIT_DEPTH
};

// Configuration parameters for the CDC (Communication Device Class).
struct CDCClassConfig
{
public:
	PacketSizes ReceiveBufferSize; // Buffer size allocated for receiving data.
	PacketSizes SendBufferSize;    // Buffer size allocated for sending data.
};

// Configuration parameters for the AMC (Audio Multi-Channel Class).
struct AMCClassConfig
{
public:
	uint32_t SupportedSampleRates[SAMPLE_RATE_COUNT] = {}; // Array of supported sample rates (e.g., 44100, 48000).
	puint8_t SupportedSampleRateCount = 1;                 // Total number of supported sample rates.
	uint8_t DefaultSampleRateIndex = 0;                   // Array index for the default sample rate.

	BitDepths SupportedBitDepths[BIT_DEPTH_COUNT] = {};  // Array of supported bit depths (e.g., 16, 24).
	puint8_t SupportedBitDepthCount = 1;                   // Total number of supported bit depths.
	uint8_t DefaultBitDepthIndex = 0;                     // Array index for the default bit depth.

	cc_uint8_t<0, 2> InputChannelCount = 0;                        // Number of input (capture) audio channels.
	cc_uint8_t<0, 2> OutputChannelCount = 0;                       // Number of output (playback) audio channels.

	bool EnableHardwareVolumeControl = false;               // Indicates if hardware volume control is supported/enabled.
	dBGain MinimumVolume;                           // Minimum volume level (in dB).
	dBGain MaximumVolume;                           // Maximum volume level (in dB).
	dBGain VolumeResolution;                        // Volume resolution (in dB).
	bool EnableHardwareMute = true;                        // Indicates if hardware mute control is supported/enabled.

	cstr InputTitle = nullptr;										// Terminal title for the audio interface (e.g., "Line In", "Microphone").
	cstr OutputTitle = nullptr;										// Terminal title for the audio interface (e.g., "Line Out", "Speakers").
};

// Enumeration of supported USB device classes.
enum class USBDeviceClasses
{
	CDC = 0, // Communication Device Class (Serial Port).
	AMC,     // Audio Multi-Channel Class.
};

// Represents a node containing a specific USB class configuration.
struct USBClassNode
{
public:
	USBClassNode(void)
		: Class(USBDeviceClasses::CDC)
	{}

	explicit USBClassNode(const CDCClassConfig& Config)
		: Class(USBDeviceClasses::CDC),
		CDC(Config)
	{}

	explicit USBClassNode(const AMCClassConfig& Config)
		: Class(USBDeviceClasses::AMC),
		AMC(Config)
	{}

	~USBClassNode(void)
	{}

public:
	USBDeviceClasses Class; // The selected USB class type for this node.

	// Union to hold the specific configuration based on the class type.
	union
	{
		CDCClassConfig CDC; // CDC specific configuration.
		AMCClassConfig AMC; // AMC specific configuration.
	};
};

// Profile configuration for a USB Device.
struct USBDeviceProfile
{
public:
	uint16_t VendorID;      // The Vendor ID (VID) of the USB device.
	uint16_t ProductID;     // The Product ID (PID) of the USB device.
	uint16_t Version;       // The device release number (bcdDevice).

	cstr Manufacturer;    // String representing the manufacturer's name.
	cstr Product;         // String representing the product's name.
	cstr SerialNumber;    // String representing the device's serial number.

	uint8_t MaxPowerCurrent; // Maximum power consumption in mA (must be mapped properly in descriptors).

	bool IsSelfPowered;    // Indicates if the device is self-powered (true) or bus-powered (false).

	USBClassNode ClassNodes[MaxClassCount]; // Array of configured class nodes for this device.
	co_uint8_t<0, MaxClassCount> ClassNodeCount = 0; // Total count of active class nodes.
};

// Enumeration of supported USB host classes.
enum class USBHostClasses
{
	MIDI // MIDI Host Class.
};

// Information regarding a device attached to the USB Host.
struct USBAttachedDeviceInfo
{
public:
	uint16_t VendorID;       // Vendor ID of the attached device.
	uint16_t ProductID;      // Product ID of the attached device.
	uint8_t DeviceClass;     // Standard class code of the attached device.
	uint8_t DeviceSubClass;  // Standard subclass code of the attached device.
	uint8_t Protocol;        // Standard protocol code of the attached device.
	uint8_t Speed;           // Operating speed of the attached device (e.g., Low, Full, High).
	uint8_t MaxPacketSize0;  // Maximum packet size supported by endpoint 0.

	char Manufacturer[64]; // Parsed manufacturer string from the attached device.
	char Product[64];      // Parsed product string from the attached device.
	char SerialNumber[64]; // Parsed serial number string from the attached device.
};

// Profile configuration for a USB Host.
struct USBHostProfile
{
public:
	uint16_t MaxSuppliedCurrent; // Maximum current the host is capable of supplying to devices (in mA).

	bool EnableVBUSPowerControl; // Indicates whether the host actively controls VBUS power.

	USBHostClasses SupportedClasses[MaxClassCount]; // Array of USB classes supported by this host.
	co_uint8_t<0, MaxClassCount> SupportedClassCount = 0; // Total number of supported host classes.
};

// Enumeration of overall USB operational modes.
enum class USBModes
{
	Device = 0, // USB operates as a Peripheral Device.
	Host        // USB operates as a Host controller.
};

// The primary profile structure configuring the entire USB peripheral.
struct USBProfile
{
public:
	USBProfile(void)
		: Mode(USBModes::Device),
		Device{}
	{}

	~USBProfile(void) {}

public:
	USBModes Mode; // The operational mode determining how the USB hardware behaves.

	// Union holding the corresponding profile based on the selected mode.
	union
	{
		USBDeviceProfile Device; // Configuration utilized when operating in Device mode.
		USBHostProfile Host;     // Configuration utilized when operating in Host mode.
	};
};

#endif