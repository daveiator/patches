#include "daisy_patch.h"
#include "daisysp.h"

using namespace daisy;
using namespace daisysp;

/** This is the type of display we use on the patch. This is provided here for better readability. */
using OledDisplayType = decltype(daisy::DaisyPatch::display);

const int canvasOledDisplay = 0; // the unique ID for the OLED display canvas, used by the UI system to identify it.

// These will be called from the UI system. @see InitUi() in UiSystemDemo.cpp
void FlushCanvas(const daisy::UiCanvasDescriptor& canvasDescriptor)
{
    if(canvasDescriptor.id_ == canvasOledDisplay)
    {
        OledDisplayType& display
            = *((OledDisplayType*)(canvasDescriptor.handle_));
        display.Update();
    }
}
void ClearCanvas(const daisy::UiCanvasDescriptor& canvasDescriptor)
{
    if(canvasDescriptor.id_ == canvasOledDisplay)
    {
        OledDisplayType& display
            = *((OledDisplayType*)(canvasDescriptor.handle_));
        display.Fill(false);
    }
}

DaisyPatch hw;

MidiUsbHandler midi_usb;

int midi_channel = 1;

int gate_cc_channels[2] = {31, 32};

int cv_cc_channels[4] = {21, 22, 23, 24};

int gate_midi_values[2] = {0, 0};

int cv_midi_values[4] = {0, 0, 0, 0};

int dot_counter = 1;

bool tx_flag = false;

void SendMidiCC(uint8_t cc, uint8_t value)
{
	uint8_t msg[3] = { static_cast<uint8_t>(0xB0 | ((midi_channel - 1) & 0x0F)),
					   cc & 0x7F,
					   value & 0x7F };
	midi_usb.SendMessage(msg, 3);
	hw.midi.SendMessage(msg, 3);
}

void ProcessMIDI()
{
	//Gate
	for(int i = 0; i < 2; i++)
	{
		uint8_t val = hw.gate_input[i].State() ? 127 : 0;
		if (val != gate_midi_values[i])
		{
			SendMidiCC(gate_cc_channels[i], val);
			tx_flag = true;
		}
		gate_midi_values[i] = val;
	}

	//CV
	for(int i = 0; i < 4; i++)
	{
		float val = 1.0f - hw.controls[i].GetRawFloat();
		uint8_t midi_val = static_cast<uint8_t>(val * 127);
		if (midi_val != cv_midi_values[i])
		{
			SendMidiCC(cv_cc_channels[i], midi_val);
			tx_flag = true;
		}
		cv_midi_values[i] = midi_val;
	}
}

void DrawUI()
{
	char buf[32];
	int i_y = 0;
	
	//Header and MIDI channel info
	hw.display.Fill(false);
	hw.display.DrawRect(0, i_y, 127, i_y + 8, true, true);
	hw.display.SetCursor(1, i_y);
	hw.display.WriteString("bhlr@commandbridge", Font_6x8, false);
	i_y += 9;
	// MIDI channel info
	hw.display.SetCursor(0, i_y);
	snprintf(buf, sizeof(buf), "SENDING ON MIDI_CH=%02d", midi_channel);
	hw.display.WriteString(buf, Font_4x6, true);
	int bounce_dots = (dot_counter < 180) ? (dot_counter / 30) : ((359 - dot_counter) / 30);
	for (int i = 0; i < bounce_dots; i++)
	{
		hw.display.WriteString(".", Font_4x6, true);
	}
	dot_counter = (dot_counter + 1) % 360;

	if (tx_flag) {
		hw.display.DrawRect(123, i_y + 2, 125, i_y + 4, true, false);
		tx_flag = false;
	} else {
		hw.display.DrawRect(124, i_y + 3, 124, i_y + 3, true, true);
	}

	i_y += 7;

	// Gate states
	hw.display.SetCursor(0, i_y);
	snprintf(buf, sizeof(buf), "G1>CC%02d ", gate_cc_channels[0]);
	hw.display.WriteString(buf, Font_5x8, true);
	snprintf(buf, sizeof(buf), "%s", gate_midi_values[0] > 0 ? "ON " : "OFF");
	hw.display.WriteString(buf, Font_5x8, !hw.gate_input[0].State());
	hw.display.SetCursor(64, i_y);
	snprintf(buf, sizeof(buf), "G2>CC%02d ", gate_cc_channels[1]);
	hw.display.WriteString(buf, Font_5x8, true);
	snprintf(buf, sizeof(buf), "%s", gate_midi_values[1] > 0 ? "ON " : "OFF");
	hw.display.WriteString(buf, Font_5x8, !hw.gate_input[1].State());
	i_y += 8;

	for(int i = 0; i < 4; i++)
	{
		hw.display.SetCursor(0, i_y);
		snprintf(buf, sizeof(buf), "CV%d>CC%02d,VAL=%03d", i + 1, cv_cc_channels[i], cv_midi_values[i]);
		hw.display.WriteString(buf, Font_6x7, true);
		//horizontal bar
		int bar_width = cv_midi_values[i];
		hw.display.DrawRect(0, i_y + 7, bar_width, i_y + 8, true, true);
		i_y += 9;
	}

	hw.display.Update();
}

void startupScreen(const char* text_lines[], int delay_ms)
{
	hw.display.Fill(false);
	hw.display.DrawRect(0, 0, 127, 63, true, false);
	for(int i = 0; text_lines[i] != nullptr; i++)
	{
		hw.display.SetCursor(6, i * 10);
		hw.display.WriteString(text_lines[i], Font_6x8, true);
		hw.display.Update();
		hw.DelayMs(delay_ms);
	}
	hw.DelayMs(delay_ms);	
}

void AudioCallback(AudioHandle::InputBuffer in, AudioHandle::OutputBuffer out, size_t size)
{
	for (size_t i = 0; i < size; i++)
	{
		out[0][i] = in[0][i];
		out[1][i] = in[1][i];
		out[2][i] = in[2][i];
		out[3][i] = in[3][i];
	}
}

void TimerCallback(void* _data)
{
	hw.ProcessAllControls();
	ProcessMIDI();
	DrawUI();
}

int main(void)
{
	hw.Init();
	
	// Startup text;
	const char* startup_text[] = {
		"bhlr",
		"commandbridge",
		"cv2midi",
		"v0.1.0",
		"initianlizing...",
		nullptr
	};
	startupScreen(startup_text, 200);

	// Init
	
	//Audio Passthrough
	hw.SetAudioBlockSize(4);
	hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);
	hw.StartAdc();
	hw.StartAudio(AudioCallback);

	// MIDI over USB
	MidiUsbHandler::Config midi_cfg;
    midi_cfg.transport_config.periph = MidiUsbTransport::Config::INTERNAL;
	midi_usb.Init(midi_cfg);

	// MIDI Timer
	TimerHandle::Config timer_cfg;
	timer_cfg.periph = TimerHandle::Config::Peripheral::TIM_3;
	timer_cfg.period = 2000000;
	timer_cfg.enable_irq = true;

	TimerHandle timer;
	timer.Init(timer_cfg);
	timer.SetCallback(TimerCallback, nullptr);
	timer.SetPrescaler(200);

	timer.Start();


	while(1) {}
}