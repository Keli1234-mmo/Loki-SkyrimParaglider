#include "LokiParaglider.h"

namespace Config
{
	namespace Settings
	{
		static REX::INI::F32 fFallSpeed{ "SETTINGS"sv, "fFallSpeed"sv, 0.0f };
		static REX::INI::F32 fGaleSpeed{ "SETTINGS"sv, "fGaleSpeed"sv, 0.0f };
	}

	static void Load()
	{
		auto ini = REX::INI::SettingStore::GetSingleton();
		ini->Init(
			"Data/SKSE/plugins/Paraglider.ini",
			"Data/SKSE/plugins/ParagliderCustom.ini");
		ini->Load();

		LokiParaglider::fFallSpeed = Settings::fFallSpeed;
		LokiParaglider::fGaleSpeed = Settings::fGaleSpeed;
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
