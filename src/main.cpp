#include "LokiParaglider.h"

#include <fstream>
#include <string>

namespace Config
{
	static void LoadFile(const char* a_path)
	{
		std::ifstream file(a_path);
		if (!file.is_open())
		{
			return;
		}

		std::string line;
		while (std::getline(file, line))
		{
			while (!line.empty() && (line.back() == '\r' || line.back() == ' ' || line.back() == '\t'))
			{
				line.pop_back();
			}

			const auto first = line.find_first_not_of(" \t");
			if (first == std::string::npos || line[first] == ';' || line[first] == '#' || line[first] == '[')
			{
				continue;
			}
			line.erase(0, first);

			const auto eq = line.find('=');
			if (eq == std::string::npos)
			{
				continue;
			}

			std::string key = line.substr(0, eq);
			std::string val = line.substr(eq + 1);

			while (!key.empty() && (key.back() == ' ' || key.back() == '\t'))
			{
				key.pop_back();
			}

			const auto valFirst = val.find_first_not_of(" \t");
			if (valFirst == std::string::npos)
			{
				continue;
			}
			val.erase(0, valFirst);

			try
			{
				if (key == "fFallSpeed")
				{
					LokiParaglider::fFallSpeed = std::stof(val);
				}
				else if (key == "fGaleSpeed")
				{
					LokiParaglider::fGaleSpeed = std::stof(val);
				}
			}
			catch (...)
			{
			}
		}
	}

	static void Load()
	{
		LokiParaglider::fFallSpeed = -2.30f;
		LokiParaglider::fGaleSpeed = 15.00f;

		LoadFile("Data/SKSE/plugins/Paraglider.ini");
		LoadFile("Data/SKSE/plugins/ParagliderCustom.ini");
	}
}

namespace
{
	void MessageCallback(SKSE::MessagingInterface::Message* a_msg)
	{
		switch (a_msg->type)
		{
		case SKSE::MessagingInterface::kPostLoad:
		{
			LokiParaglider::InstallHooks();
			break;
		}
		case SKSE::MessagingInterface::kDataLoaded:
			// load settings
			Config::Load();
			LokiParaglider::InstallInputSink();

			// load forms
			if (auto data = RE::TESDataHandler::GetSingleton())
			{
				LokiParaglider::NotRevalisGale = data->LookupForm<RE::EffectSetting>(0x10C68, "Paragliding.esp"sv);
				if (!LokiParaglider::NotRevalisGale)
				{
					LokiParaglider::NotRevalisGale = RE::TESForm::LookupByEditorID<RE::EffectSetting>("NotRevalisGaleMGEF"sv);
					if (!LokiParaglider::NotRevalisGale)
					{
						REX::WARN("Failed to find NotRevalisGaleMGEF.");
						RE::DebugMessageBox("Warning: Paragliding.esp is either not loaded, or has been modified.\nTarhiel's Gale will not work until you fix this.\n\nReinstall the mod and ensure it's enabled in your mod manager.");
					}
				}

				LokiParaglider::ParagliderForm = data->LookupForm<RE::TESObjectMISC>(0x00802, "Paragliding.esp"sv);
				if (!LokiParaglider::ParagliderForm)
				{
					LokiParaglider::ParagliderForm = RE::TESForm::LookupByEditorID<RE::TESObjectMISC>("Paraglider_gnd"sv);
					if (!LokiParaglider::ParagliderForm)
					{
						REX::WARN("Failed to find ParagliderForm.");
					}
				}
			}
			break;

		default:
			break;
		}
	}
}

SKSE_PLUGIN_LOAD(const SKSE::LoadInterface* a_skse)
{
	SKSE::Init(a_skse, { .trampoline = true, .trampolineSize = 128 });
	SKSE::GetMessagingInterface()->RegisterListener(MessageCallback);
	return true;
}
