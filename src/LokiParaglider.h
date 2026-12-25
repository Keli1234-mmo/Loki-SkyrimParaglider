#pragma once

class LokiParaglider :
	public RE::BSTEventSink<RE::TESMagicEffectApplyEvent>,
	public RE::BSTEventSink<RE::InputEvent*>,
	public REX::TSingleton<LokiParaglider>
{
public:
	RE::BSEventNotifyControl ProcessEvent(const RE::TESMagicEffectApplyEvent* a_event, RE::BSTEventSource<RE::TESMagicEffectApplyEvent>*) override
	{
		if (a_event && NotRevalisGale)
		{
			if (NotRevalisGale->formID == a_event->magicEffect)
			{
				fStart = 0.0f;
				fProgression = 0.0f;
			}
		}

		return RE::BSEventNotifyControl::kContinue;
	}

	RE::BSEventNotifyControl ProcessEvent(RE::InputEvent* const* a_event, RE::BSTEventSource<RE::InputEvent*>*) override
	{
		if (!a_event)
		{
			return RE::BSEventNotifyControl::kContinue;
		}

		auto ui = RE::UI::GetSingleton();
		if (!ui || ui->GameIsPaused() || ui->IsApplicationMenuOpen())
		{
			return RE::BSEventNotifyControl::kContinue;
		}

		auto player = RE::PlayerCharacter::GetSingleton();
		if (!player)
		{
			return RE::BSEventNotifyControl::kContinue;
		}

		auto charController = player->GetCharController();
		if (!charController)
		{
			return RE::BSEventNotifyControl::kContinue;
		}

		auto userEvents = RE::UserEvents::GetSingleton();
		if (!userEvents)
		{
			return RE::BSEventNotifyControl::kContinue;
		}

		for (auto event = *a_event; event; event = event->next)
		{
			if (event->GetEventType() != RE::INPUT_EVENT_TYPE::kButton)
			{
				continue;
			}

			auto button = event->AsButtonEvent();
			if (!button || !button->IsDown())
			{
				continue;
			}

			if (button->QUserEvent() == userEvents->jump)
			{
				const auto state = charController->context.currentState;
				if (state != RE::hkpCharacterStateType::kOnGround)
				{
					const bool nextActivate = !bIsParagliding;
					REX::WARN("[Input] Jump in air | state={} | bIsParagliding={} | bIsActivate: {} -> {}",
						static_cast<int>(state), bIsParagliding, bIsActivate, nextActivate);
					bIsActivate = nextActivate;
					bLoggedStartReject = false;
					bTriedGraphNudge = false;
					uGroundFrames = 0;
				}
			}
		}

		return RE::BSEventNotifyControl::kContinue;
	}

	static void InstallHooks()
	{
		InstallParagliderWatcher();
		InstallMGEFApplyEventSink();
		InstallProcessEventHook();
	}

	static void InstallInputSink()
	{
		if (auto inputManager = RE::BSInputDeviceManager::GetSingleton())
		{
			inputManager->AddEventSink(LokiParaglider::GetSingleton());
		}
	}

	inline static bool               bIsActivate{ false };
	inline static bool               bIsParagliding{ false };
	inline static bool               bLoggedStartReject{ false };
	inline static bool               bTriedGraphNudge{ false };
	inline static std::uint32_t      uGroundFrames{ 0 };
	inline static float              fFallSpeed{ -2.30f };
	inline static float              fGaleSpeed{ 15.00f };
	inline static float              fStart{ 0.0f };
	inline static float              fProgression{ 0.0f };
	inline static float              fCurrentVelZ{ -2.30f };
	inline static RE::EffectSetting* NotRevalisGale{ nullptr };
	inline static RE::TESObjectMISC* ParagliderForm{ nullptr };

private:
	static void InstallParagliderWatcher()
	{
		REL::Relocation<std::uintptr_t> target{ RE::VTABLE_PlayerCharacter[0] };
		_PlayerUpdate = target.write_vfunc(0xAD, reinterpret_cast<std::uintptr_t>(PlayerUpdate));
	}

	static void InstallMGEFApplyEventSink()
	{
		if (auto ScriptEventSourceHolder = RE::ScriptEventSourceHolder::GetSingleton())
		{
			ScriptEventSourceHolder->AddEventSink<RE::TESMagicEffectApplyEvent>(LokiParaglider::GetSingleton());
		}
	}

	static void InstallProcessEventHook()
	{
		REL::Relocation<std::uintptr_t> target{ RE::VTABLE_SkyrimVM[47] };
		_ProcessEventSRCE = target.write_vfunc(0x01, reinterpret_cast<std::uintptr_t>(ProcessEventSRCE));
	}

	static void ApplyGlidePhysics(RE::bhkCharacterController* a_controller, float a_velZ)
	{
		RE::hkVector4 pos;
		a_controller->GetPositionImpl(pos, false);
		pos.quad.m128_f32[2] /= 0.0142875f;
		a_controller->fallStartHeight = pos.quad.m128_f32[2];
		a_controller->fallTime = 0.0f;

		RE::hkVector4 hkv;
		a_controller->GetLinearVelocityImpl(hkv);
		hkv.quad.m128_f32[2] = a_velZ;
		a_controller->SetLinearVelocityImpl(hkv);
	}

	static void PlayerUpdate(RE::PlayerCharacter* a_this, float a_delta)
	{
		// 在引擎物理更新前先清零 fallTime 并锁定目标垂直速度，避免引擎按 fallTime 叠加重力下坠
		if (bIsParagliding && a_this)
		{
			if (auto charController = a_this->GetCharController())
			{
				ApplyGlidePhysics(charController, fCurrentVelZ);
			}
		}

		_PlayerUpdate(a_this, a_delta);
		ParagliderLogic();
	}

	static void ParagliderLogic()
	{
		auto PlayerCharacter = RE::PlayerCharacter::GetSingleton();
		if (!PlayerCharacter)
		{
			return;
		}

		auto charController = PlayerCharacter->GetCharController();
		if (!charController)
		{
			return;
		}

		if (!bIsActivate)
		{
			const bool wasParagliding = bIsParagliding;
			bIsParagliding = false;
			bLoggedStartReject = false;
			bTriedGraphNudge = false;
			uGroundFrames = 0;

			if (PlayerCharacter->NotifyAnimationGraph("EndPara"sv))
			{
				REX::WARN("[Logic] EndPara ACCEPTED | state={}", static_cast<int>(charController->context.currentState));
				RE::hkVector4 hkv;
				charController->GetPositionImpl(hkv, false);
				hkv.quad.m128_f32[2] /= 0.0142875f;
				charController->fallStartHeight = hkv.quad.m128_f32[2];
				charController->fallTime = 0.0f;
			}
			else if (wasParagliding)
			{
				REX::WARN("[Logic] EndPara REJECTED | state={}", static_cast<int>(charController->context.currentState));
			}

			fStart = 0.0f;
			fProgression = 0.0f;
			fCurrentVelZ = fFallSpeed;
			return;
		}
		else
		{
			std::int32_t HasParaglider{ 0 };
			PlayerCharacter->GetGraphVariableInt("hasparaglider"sv, HasParaglider);

			if (HasParaglider)
			{
				if (PlayerCharacter->NotifyAnimationGraph("StartPara"sv))
				{
					if (!bIsParagliding)
					{
						RE::hkVector4 vel;
						charController->GetLinearVelocityImpl(vel);
						fStart = vel.quad.m128_f32[2];
						if (fStart < -8.0f)
						{
							fStart = -8.0f;
						}
						fProgression = 0.0f;
						fCurrentVelZ = fStart;

						REX::WARN("[Logic] StartPara ACCEPTED | state={} | fallTime={} | velZ={} | fFallSpeed={}",
							static_cast<int>(charController->context.currentState),
							charController->fallTime,
							vel.quad.m128_f32[2],
							fFallSpeed);
					}
					bIsParagliding = true;
					bLoggedStartReject = false;
					bTriedGraphNudge = false;
				}
				else if (!bIsParagliding)
				{
					if (!bLoggedStartReject)
					{
						RE::hkVector4 vel;
						charController->GetLinearVelocityImpl(vel);
						REX::WARN("[Logic] StartPara REJECTED | hasParaglider={} | state={} | fallTime={} | velZ={}",
							HasParaglider,
							static_cast<int>(charController->context.currentState),
							charController->fallTime,
							vel.quad.m128_f32[2]);
						bLoggedStartReject = true;
					}

					// 自由落体或收伞后行为图不在 JumpFall 状态时，尝试切回跳跃下落状态再接 StartPara
					if (!bTriedGraphNudge && charController->context.currentState != RE::hkpCharacterStateType::kOnGround)
					{
						const bool jf = PlayerCharacter->NotifyAnimationGraph("JumpFall"sv);
						bool       js = false;
						if (!jf)
						{
							js = PlayerCharacter->NotifyAnimationGraph("JumpStandingStart"sv);
						}
						REX::WARN("[Logic] Graph nudge | JumpFall={} | JumpStandingStart={}", jf, js);
						bTriedGraphNudge = true;
					}
				}

				if (bIsParagliding)
				{
					bool bHasEffect = NotRevalisGale && PlayerCharacter->HasMagicEffect(NotRevalisGale);

					float fSpeed = bHasEffect ? fGaleSpeed : fFallSpeed;
					float fValue = lerp(fStart, fSpeed, fProgression);
					if (fProgression < 1.00f)
					{
						fProgression += bHasEffect ? 0.02f : 0.12f;
						if (fProgression > 1.00f)
						{
							fProgression = 1.00f;
						}
					}

					fCurrentVelZ = fValue;
					ApplyGlidePhysics(charController, fCurrentVelZ);
				}

				if (charController->context.currentState == RE::hkpCharacterStateType::kOnGround)
				{
					++uGroundFrames;
					if (uGroundFrames >= 12)
					{
						REX::WARN("[Logic] Confirmed kOnGround (12 frames) -> reset | wasParagliding={}", bIsParagliding);
						bIsActivate = false;
						bIsParagliding = false;
						bLoggedStartReject = false;
						bTriedGraphNudge = false;
						uGroundFrames = 0;
						fStart = 0.0f;
						fProgression = 0.0f;
						fCurrentVelZ = fFallSpeed;
					}
				}
				else
				{
					uGroundFrames = 0;
				}
			}
			else if (!bLoggedStartReject)
			{
				REX::WARN("[Logic] hasparaglider is 0!");
				bLoggedStartReject = true;
			}
		}
	}

	static RE::BSEventNotifyControl ProcessEventSRCE(const RE::TESSwitchRaceCompleteEvent* a_event, RE::BSTEventSource<RE::TESSwitchRaceCompleteEvent>* a_source)
	{
		if (ParagliderForm)
		{
			if (auto PlayerCharacter = RE::PlayerCharacter::GetSingleton())
			{
				if (PlayerCharacter->GetInventory(
									   [&](RE::TESBoundObject& a_item)
									   {
										   return a_item.formID == ParagliderForm->formID;
									   })
						.size())
				{
					PlayerCharacter->SetGraphVariableInt("hasparaglider"sv, 1);
				}
				else
				{
					PlayerCharacter->SetGraphVariableInt("hasparaglider"sv, 0);
				}
			}
		}

		return _ProcessEventSRCE(a_event, a_source);
	}

private:
	static float lerp(float a, float b, float f)
	{
		return a + f * (b - a);
	}

	inline static REL::Relocation<decltype(PlayerUpdate)>     _PlayerUpdate;
	inline static REL::Relocation<decltype(ProcessEventSRCE)> _ProcessEventSRCE;
};
