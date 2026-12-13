#include "avi_loader.h"
#include "Hooking.h"
#include "Patching.h"

namespace avi_loader
{
	/// Makes the loader return the result of the LoadForm call instead of an unconditional true.
	struct LoadFormResultPatchAE
	{
		static inline constexpr REL::ID              relocation{ 13763 };
		static inline constexpr std::ptrdiff_t       offset{ 0xE74 };
		static inline constexpr Signature            signature{ "B0 01 4C 8B 65 00 EB 3F" };  // mov al, 1
		static inline constexpr REL::Module::Runtime runtime{ REL::Module::Runtime::AE };

		static void patch(std::uintptr_t address)
		{
			REL::safe_fill(address, REL::NOP, 2);
		}

		static inline void pre_patch() { logger::debug("Installing LoadForm result patch..."); }
		static inline void post_patch() { logger::info("Installed LoadForm result patch."); }
	};

	/// Same as LoadFormResultPatchAE. Here `mov al, 1` is shared with other record types,
	/// so the `jmp` to it is moved past it instead.
	struct LoadFormResultPatchSEVR
	{
		static inline constexpr REL::VariantID       relocation{ 13654, 0, 0x180B80 };
		static inline constexpr REL::VariantOffset   offset{ 0xD48, 0, 0xD68 };
		static inline constexpr Signature            signature{ "EB 37 48 85 FF 74 04" };  // jmp to `mov al, 1`
		static inline constexpr REL::Module::Runtime runtime{ REL::Module::Runtime::SE | REL::Module::Runtime::VR };

		static void patch(std::uintptr_t address)
		{
			REL::safe_write(address + 1, std::uint8_t{ 0x39 });
		}

		static inline void pre_patch() { logger::debug("Installing LoadForm result patch..."); }
		static inline void post_patch() { logger::info("Installed LoadForm result patch."); }
	};

	/// The LoadForm call for ActorValueInfo records in ActorValueList Load.
	struct LoadForm
	{
		static inline constexpr REL::VariantID     relocation{ 13654, 13763, 0x180B80 };
		static inline constexpr REL::VariantOffset offset{ 0xD43, 0xE6F, 0xD63 };
		static inline constexpr VariantSignature<
			"E8 ?? ?? ?? ?? EB 37",
			"E8 ?? ?? ?? ?? B0 01 4C 8B 65 00 EB 3F",
			"E8 ?? ?? ?? ?? EB 37">
			signature;

		static bool thunk(RE::TESForm* form, RE::TESFile* file)
		{
			if (form) {
				const auto existing = form->As<RE::ActorValueInfo>();
				return existing ? load(existing, file) : func(form, file);
			}

			const auto avi = RE::IFormFactory::Create<RE::ActorValueInfo>();
			if (!avi) {
				logger::error("Failed to create an ActorValueInfo for a record in {}", file->GetFilename());
				return false;
			}

			const auto result = load(avi, file);
			RE::TESDataHandler::GetSingleton()->AddFormToDataHandler(avi);
			logger::info("Loaded new ActorValueInfo {} from {}", *avi, file->GetFilename());
			return result;
		}

		// The game reads `AVSK` only into an existing skill block, which new forms don't have.
		static bool load(RE::ActorValueInfo* avi, RE::TESFile* file)
		{
			if (avi->skill) {
				return func(avi, file);
			}

			avi->skill = new RE::ActorValueInfo::Skill{ std::numeric_limits<float>::quiet_NaN() };  // useMult

			const auto result = func(avi, file);

			// No `AVSK` in the record.
			if (std::isnan(avi->skill->useMult)) {
				delete avi->skill;
				avi->skill = nullptr;
			}

			return result;
		}

		static inline void pre_hook()
		{
			logger::debug("Installing LoadForm hook...");
			stl::install_patch<LoadFormResultPatchAE>();
			stl::install_patch<LoadFormResultPatchSEVR>();
		}

		static inline void post_hook() { logger::info("Installed LoadForm hook."); }

		static inline REL::Relocation<decltype(thunk)> func;
	};

	/// Resolves compile index for loaded AVI's associatedSkill.
	/// By default `SNAM` is read from a plugin and used as-is, because the game only knows about skills defined in `Skyrim.esm`.
	/// So for our loaded AVIs we need to do the resolution ourselves.
	struct InitItem
	{
		using Target = RE::ActorValueInfo;
		static inline constexpr std::size_t index{ 0x13 };

		static void thunk(RE::ActorValueInfo* avi)
		{
			if (!avi->IsInitialized()) {
				resolve_skills(avi);
			}
			func(avi);
		}

		// Until the form is initialized, `associatedSkill` holds the form id from the record.
		static void resolve_skills(RE::ActorValueInfo* avi)
		{
			const auto file = avi->GetFile();

			std::vector<RE::BGSSkillPerkTreeNode*>        nodes{ avi->perkTree };
			std::unordered_set<RE::BGSSkillPerkTreeNode*> visited;
			while (!nodes.empty()) {
				const auto node = nodes.back();
				nodes.pop_back();
				if (!node || !visited.insert(node).second) {
					continue;
				}

				if (auto formID = static_cast<RE::FormID>(reinterpret_cast<std::uintptr_t>(node->associatedSkill))) {
					RE::TESForm::AddCompileIndex(formID, file);
					node->associatedSkill = reinterpret_cast<RE::ActorValueInfo*>(static_cast<std::uintptr_t>(formID));
				}

				nodes.insert(nodes.end(), node->children.begin(), node->children.end());
			}
		}

		static inline void pre_hook() { logger::debug("Installing InitItem hook..."); }
		static inline void post_hook() { logger::info("Installed InitItem hook."); }

		static inline REL::Relocation<decltype(thunk)> func;
	};

	void install()
	{
		stl::install_hook<LoadForm>();
		stl::install_hook<InitItem>();
	}
}
