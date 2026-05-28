#include "daisy_patch.h"
#include "daisysp.h"
#include <cstdio>

using namespace daisy;
using namespace daisysp;

DaisyPatch hw;

int current_x = 0;

int waveform_buffer[128];

int skipped_samples = 0;

const int width = hw.display.Width();
const int height = hw.display.Height();

void DrawDottedLine(int x1, int y1, int x2, int y2, int dash_size, int space_size, bool color)
{
	int deltaX = abs((int)x2 - (int)x1);
	int deltaY = abs((int)y2 - (int)y1);
	int signX  = ((x1 < x2) ? 1 : -1);
	int signY  = ((y1 < y2) ? 1 : -1);
	int error  = deltaX - deltaY;
	int error2;

	int interval_count = 0;
	int interval_size = dash_size + space_size;

	
	while((x1 != x2) || (y1 != y2))
	{
		if (interval_count < dash_size)
		{
			hw.display.DrawPixel(x1, y1, color);
		}
		interval_count = (interval_count + 1) % interval_size;
		error2 = error * 2;
		if(error2 > -deltaY)
		{
			error -= deltaY;
			x1 += signX;
		}
		
		if(error2 < deltaX)
		{
			error += deltaX;
			y1 += signY;
		}
	}
	if (interval_count < dash_size)
	{
		hw.display.DrawPixel(x2, y2, color);
	}
}
	
void DrawUI()
{
	hw.display.Fill(false);
	int skip = (int)(hw.GetKnobValue(DaisyPatch::CTRL_1) * 100.f) + 1; // add 1 to avoid divide by zero
	int trigger_threshold = (int)(hw.GetKnobValue(DaisyPatch::CTRL_2) * 128.f) % 64;
	bool trigger_rising = hw.GetKnobValue(DaisyPatch::CTRL_2) > 0.5f;
	
	char knob_str[32];
	snprintf(knob_str, sizeof(knob_str), "Skip: %02d  ", skip);
	hw.display.SetCursor(0, 0);
	hw.display.WriteString(knob_str, Font_4x6, true);
	snprintf(knob_str, sizeof(knob_str), "Trig: %02d", trigger_threshold);
	hw.display.WriteString(knob_str, Font_4x6, true);
	
	DrawDottedLine(0, height / 2, width, height / 2, 1, 3, true); // draw center line

	DrawDottedLine(0, trigger_threshold, width, trigger_threshold, 2, 2,true); // draw trigger threshold line
	if(trigger_rising)
	{
		// draw arrow pointing up
		if(trigger_threshold > 2)
		{
			hw.display.DrawLine(2, trigger_threshold - 2, 3, trigger_threshold - 3, true);
			hw.display.DrawLine(3, trigger_threshold - 3, 4, trigger_threshold - 2, true);
		}
	} else {
		// draw arrow pointing down
		if(trigger_threshold < height - 2)
		{
			hw.display.DrawLine(2, trigger_threshold + 2, 3, trigger_threshold + 3, true);
			hw.display.DrawLine(3, trigger_threshold + 3, 4, trigger_threshold + 2, true);
		}
	}

	int last_point[2] = {0, waveform_buffer[0]};
	for (int x = 1; x < width; x++)
	{
		int current_point[2] = {x, waveform_buffer[x]};
		hw.display.DrawLine(last_point[0], last_point[1], current_point[0], current_point[1], true);
		last_point[0] = current_point[0];
		last_point[1] = current_point[1];
	}

	hw.display.Update();
}

void FillWaveformBuffer(const float *buffer, size_t size)
{
	int skip = (int)(hw.GetKnobValue(DaisyPatch::CTRL_1) * 100.f) + 1; // add 1 to avoid divide by zero
	int trigger_threshold = (int)(hw.GetKnobValue(DaisyPatch::CTRL_2) * 128.f) % 64;
	bool trigger_rising = hw.GetKnobValue(DaisyPatch::CTRL_2) > 0.5f;
	for (size_t i = 0; i < size; i++)
	{
		skipped_samples++;
		if (skipped_samples < skip)
		{
			continue;
		}
		
		const int y = (buffer[i] + 1.f) * (height / 2.f);
		
		if (current_x == 0 && (trigger_rising ? y > trigger_threshold : y < trigger_threshold)) // wait for signal to rise above threshold before starting to draw
		{
			continue;
		}
		
		waveform_buffer[current_x] = y;
		current_x++;
		if (current_x == width)
		{
			current_x = 0;
		}
		skipped_samples = 0;
	}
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
	FillWaveformBuffer(in[0], size);
}

int main(void)
{
	hw.Init();
	hw.SetAudioBlockSize(4); // number of samples handled per callback
	hw.SetAudioSampleRate(SaiHandle::Config::SampleRate::SAI_48KHZ);
	hw.StartAdc();
	hw.StartAudio(AudioCallback);
	while(1) {
		hw.ProcessAllControls();
		DrawUI();
	}
}
