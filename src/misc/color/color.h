#ifndef COLOR_H
#define COLOR_H

#include <iostream>
#include <string>
#include <vector>

std::vector<int> interpolate(int r, int g, int b, int r2, int g2, int b2, int stepNumber, int lastStepNumber)
{
	return {
		(int)((r2 - r) * stepNumber / lastStepNumber + r),
		(int)((g2 - g) * stepNumber / lastStepNumber + g),
		(int)((b2 - b) * stepNumber / lastStepNumber + b),
	};
}

std::string rgb(int r, int g, int b, std::string text)
{
	return "\x1b[38;2;" + std::to_string(r) + ";" + std::to_string(g) + ";" + std::to_string(b) + "m" + text + "\x1b[0m";
}

std::string gradient(int r, int g, int b, int r2, int g2, int b2, std::string text)
{
	std::string buff;

	for (int i = 0; i < text.length(); i++)
	{
		auto col = interpolate(r, g, b, r2, g2, b2, i, text.length());

		std::string ch_str;

		ch_str.push_back(text.at(i));

		buff += rgb(col.at(0), col.at(1), col.at(2), ch_str);
	}

	return buff;
}

#endif COLOR_H