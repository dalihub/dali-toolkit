/*
 * Copyright (c) 2026 Samsung Electronics Co., Ltd.
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 * http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS,
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 *
 */

// CLASS HEADER
#include <dali-toolkit/internal/text/multi-language-support-impl.h>

// EXTERNAL INCLUDES
#include <dali/devel-api/adaptor-framework/environment-variable.h>
#include <dali/devel-api/common/singleton-service.h>
#include <dali/integration-api/adaptor-framework/adaptor.h>
#include <dali/integration-api/adaptor-framework/locale-context.h>
#include <dali/integration-api/debug.h>
#include <algorithm>
#include <array>
#include <queue>
#include <vector>

// INTERNAL INCLUDES
#include <dali-toolkit/internal/text/emoji-helper.h>
#include <dali-toolkit/internal/text/multi-language-helper-functions.h>

namespace DALI_NAMESPACE
{
namespace Toolkit
{
namespace
{
static constexpr Dali::TypeInfoId gSingletonTypeInfoId = DALI_TYPE_ID(Text::MultilanguageSupport);

#if defined(DEBUG_ENABLED)
Debug::Filter* gLogFilter = Debug::Filter::New(Debug::NoLogging, true, "LOG_MULTI_LANGUAGE_SUPPORT");
#endif

const Dali::Toolkit::Text::Character UTF32_A     = 0x0041;
const Dali::Toolkit::Text::Character UTF32_COLON = 0x3A;
const Dali::Toolkit::Text::Character UTF32_EMOJI = 0x1F600; // Grinning Face

const char* DALI_TEXT_ENABLE_ICU("DALI_TEXT_ENABLE_ICU");
const int   DEFAULT_ENABLE_ICU   = 0;
const char* THAILAND_LOCALE_CODE = "th_TH";

constexpr size_t MAX_FONT_ID_LOOKUP_CACHE_SIZE = 32u;

} // namespace

namespace Text
{
namespace Internal
{

namespace
{
struct KeycapSequenceInfo
{
  Length length{0u};
  bool   hasColorSelector{false};
  bool   hasTextSelector{false};
};

bool GetKeycapSequenceInfo(const Character* const textBuffer, const Length currentCharacterIndex,
                           const Length lastCharacterIndex, KeycapSequenceInfo& sequenceInfo)
{
  if(!IsStartForKeycapSequence(*(textBuffer + currentCharacterIndex)))
  {
    return false;
  }

  Length index = currentCharacterIndex + 1u;
  while(index <= lastCharacterIndex &&
        (TextAbstraction::IsEmojiPresentationSelector(*(textBuffer + index)) ||
         TextAbstraction::IsTextPresentationSelector(*(textBuffer + index))))
  {
    sequenceInfo.hasColorSelector =
      sequenceInfo.hasColorSelector || TextAbstraction::IsEmojiPresentationSelector(*(textBuffer + index));
    sequenceInfo.hasTextSelector =
      sequenceInfo.hasTextSelector || TextAbstraction::IsTextPresentationSelector(*(textBuffer + index));
    ++index;
  }

  if(index <= lastCharacterIndex && TextAbstraction::IsCombiningEnclosingKeycap(*(textBuffer + index)))
  {
    sequenceInfo.length = index - currentCharacterIndex + 1u;
    return true;
  }

  return false;
}

bool IsSameFontDescription(const TextAbstraction::FontDescription& lhs,
                           const TextAbstraction::FontDescription& rhs)
{
  return lhs.path == rhs.path &&
         lhs.family == rhs.family &&
         lhs.width == rhs.width &&
         lhs.weight == rhs.weight &&
         lhs.slant == rhs.slant &&
         lhs.type == rhs.type;
}

struct LastFontIdLookupCache
{
  bool                  isValid{false};
  FontIdLookupCacheItem item;
};

bool IsSameFontIdLookupCacheItem(const FontIdLookupCacheItem&            item,
                                 const TextAbstraction::FontDescription& fontDescription,
                                 const TextAbstraction::PointSize26Dot6  pointSize,
                                 const TextAbstraction::FaceIndex        faceIndex,
                                 const std::size_t                       variationsMapHash)
{
  return item.pointSize == pointSize &&
         item.faceIndex == faceIndex &&
         item.variationsMapHash == variationsMapHash &&
         IsSameFontDescription(item.fontDescription, fontDescription);
}

void StoreFontIdLookupCacheItem(FontIdLookupCacheItem&                  item,
                                const TextAbstraction::FontDescription& fontDescription,
                                const TextAbstraction::PointSize26Dot6  pointSize,
                                const TextAbstraction::FaceIndex        faceIndex,
                                const std::size_t                       variationsMapHash,
                                const FontId                            fontId)
{
  item.fontDescription   = fontDescription;
  item.pointSize         = pointSize;
  item.faceIndex         = faceIndex;
  item.variationsMapHash = variationsMapHash;
  item.fontId            = fontId;
}

bool FontSupportsKeycapTextSequence(TextAbstraction::FontClient& fontClient, FontId fontId,
                                    const Character* const textBuffer, Length sequenceStart, Length sequenceLength)
{
  if(0u == fontId || fontClient.IsColorFont(fontId))
  {
    return false;
  }

  for(Length index = sequenceStart; index < sequenceStart + sequenceLength; ++index)
  {
    const Character character = *(textBuffer + index);
    if(TextAbstraction::IsEmojiPresentationSelector(character) ||
       TextAbstraction::IsTextPresentationSelector(character))
    {
      continue;
    }

    if(!fontClient.IsCharacterSupportedByFont(fontId, character))
    {
      return false;
    }
  }

  return true;
}

FontId FindColorEmojiFontForSequence(TextAbstraction::FontClient&            fontClient,
                                     const TextAbstraction::FontDescription& fontDescription,
                                     const TextAbstraction::PointSize26Dot6& pointSize)
{
  FontId fontId = fontClient.FindFallbackFont(UTF32_EMOJI, fontDescription, pointSize, true);
  if(0u != fontId && fontClient.IsColorFont(fontId))
  {
    return fontId;
  }

  fontId = fontClient.FindDefaultFont(UTF32_EMOJI, pointSize, true);
  if(0u != fontId && fontClient.IsColorFont(fontId))
  {
    return fontId;
  }

  return 0u;
}

FontId FindTextFontForKeycapSequence(TextAbstraction::FontClient&            fontClient,
                                     const Character* const                  textBuffer,
                                     Length                                  sequenceStart,
                                     Length                                  sequenceLength,
                                     FontId                                  preferredFontId,
                                     const TextAbstraction::FontDescription& fontDescription,
                                     const TextAbstraction::PointSize26Dot6& pointSize)
{
  if(FontSupportsKeycapTextSequence(fontClient, preferredFontId, textBuffer, sequenceStart, sequenceLength))
  {
    return preferredFontId;
  }

  const Character keycap = *(textBuffer + sequenceStart + sequenceLength - 1u);
  FontId          fontId = fontClient.FindFallbackFont(keycap, fontDescription, pointSize, false);
  if(FontSupportsKeycapTextSequence(fontClient, fontId, textBuffer, sequenceStart, sequenceLength))
  {
    return fontId;
  }

  fontId = fontClient.FindDefaultFont(keycap, pointSize, false);
  if(FontSupportsKeycapTextSequence(fontClient, fontId, textBuffer, sequenceStart, sequenceLength))
  {
    return fontId;
  }

  return 0u;
}

FontId FindTextPresentationFontForCharacter(TextAbstraction::FontClient&            fontClient,
                                            Character                               character,
                                            const TextAbstraction::FontDescription& fontDescription,
                                            const TextAbstraction::PointSize26Dot6& pointSize)
{
  FontId fontId = fontClient.FindFallbackFont(character, fontDescription, pointSize, false);
  if(0u != fontId && !fontClient.IsColorFont(fontId) && fontClient.IsCharacterSupportedByFont(fontId, character))
  {
    return fontId;
  }

  fontId = fontClient.FindDefaultFont(character, pointSize, false);
  if(0u != fontId && !fontClient.IsColorFont(fontId) && fontClient.IsCharacterSupportedByFont(fontId, character))
  {
    return fontId;
  }

  return 0u;
}

bool CanReusePreviousEmojiFont(TextAbstraction::FontClient& fontClient, FontId previousFontId, Character character)
{
  if(0u == previousFontId)
  {
    return false;
  }

  if(TextAbstraction::IsEmojiPresentationSelector(character) ||
     TextAbstraction::IsTextPresentationSelector(character) ||
     TextAbstraction::IsZeroWidthJoiner(character) ||
     TextAbstraction::IsEmojiModifier(character) ||
     TextAbstraction::IsCombiningEnclosingKeycap(character) ||
     TextAbstraction::IsTagSpec(character) ||
     TextAbstraction::IsTagEnd(character))
  {
    return true;
  }

  return fontClient.IsCharacterSupportedByFont(previousFontId, character);
}

void CheckFontSupportsCharacter(bool& isValidFont, bool& isCommonScript, const Character& character,
                                ValidateFontsPerScript**& validFontsPerScriptCacheBuffer, const Script& script,
                                FontId& fontId, TextAbstraction::FontClient& fontClient,
                                const bool isValidCachedDefaultFont, const FontId& cachedDefaultFontId,
                                const TextAbstraction::FontDescription& currentFontDescription,
                                const TextAbstraction::PointSize26Dot6& currentFontPointSize,
                                DefaultFonts**& defaultFontPerScriptCacheBuffer, bool findFallbackFont,
                                bool useFallbackFontCache)
{
  // Need to check if the given font supports the current character.
  if(!isValidFont && !findFallbackFont) // (1)
  {
    // Whether the current character is common for all scripts (i.e. white spaces, ...)

    // Is not desirable to cache fonts for the common script.
    //
    // i.e. Consider the text " हिंदी", the 'white space' has assigned the DEVANAGARI script.
    //      The user may have set a font or the platform's default is used.
    //
    //      As the 'white space' is the first character, no font is cached so the font validation
    //      retrieves a glyph from the given font.
    //
    //      Many fonts support 'white spaces' so probably the font set by the user or the platform's default
    //      supports the 'white space'. However, that font may not support the DEVANAGARI script.
    isCommonScript =
      TextAbstraction::IsCommonScript(character) || TextAbstraction::IsEmojiPresentationSelector(character);

    // Check in the valid fonts cache.
    ValidateFontsPerScript* validateFontsPerScript = *(validFontsPerScriptCacheBuffer + script);

    if(NULL != validateFontsPerScript)
    {
      // This cache stores valid fonts set by the user.
      isValidFont = validateFontsPerScript->IsValidFont(fontId);

      // It may happen that a validated font for a script doesn't have all the glyphs for that script.
      // i.e a font validated for the CJK script may contain glyphs for the chinese language but not for the Japanese.
      if(isValidFont)
      {
        // Checks if the current character is supported by the font is needed.
        isValidFont = fontClient.IsCharacterSupportedByFont(fontId, character);
      }
    }

    if(!isValidFont) // (2)
    {
      // The selected font is not stored in any cache.

      // Checks if the current character is supported by the selected font.
      isValidFont = fontClient.IsCharacterSupportedByFont(fontId, character);

      // If there is a valid font, cache it.
      if(isValidFont && !isCommonScript)
      {
        if(NULL == validateFontsPerScript)
        {
          validateFontsPerScript = new ValidateFontsPerScript();

          *(validFontsPerScriptCacheBuffer + script) = validateFontsPerScript;
        }

        validateFontsPerScript->Cache(fontId);
      }

      if(!isValidFont && (fontId != cachedDefaultFontId) && (!TextAbstraction::IsNewParagraph(character))) // (3)
      {
        // The selected font by the user or the platform's default font has failed to validate the character.

        // Checks if the previously discarted cached default font supports the character.
        bool isValidCachedFont = false;
        if(isValidCachedDefaultFont)
        {
          isValidCachedFont = fontClient.IsCharacterSupportedByFont(cachedDefaultFontId, character);
        }

        if(isValidCachedFont)
        {
          // Use the cached default font for the script if there is one.
          fontId      = cachedDefaultFontId;
          isValidFont = true;
        }
        else
        {
          // There is no valid cached default font for the script.

          DefaultFonts* defaultFontsPerScript = NULL;

          // Find a fallback-font.
          fontId = fontClient.FindFallbackFont(character, currentFontDescription, currentFontPointSize, false);

          if(0u == fontId)
          {
            fontId = fontClient.FindDefaultFont(UTF32_A, currentFontPointSize);
          }

          if(!isCommonScript && (script != TextAbstraction::UNKNOWN))
          {
            if(useFallbackFontCache)
            {
              // Cache the font if it is not an unknown script.
              if(NULL == defaultFontsPerScript)
              {
                defaultFontsPerScript = *(defaultFontPerScriptCacheBuffer + script);

                if(NULL == defaultFontsPerScript)
                {
                  defaultFontsPerScript                       = new DefaultFonts();
                  *(defaultFontPerScriptCacheBuffer + script) = defaultFontsPerScript;
                }
              }

              // the fontId is cached only if it has not been cached before.
              if(!isValidCachedDefaultFont)
              {
                defaultFontsPerScript->Cache(currentFontDescription, fontId);
              }
            }

            isValidFont = true;
          }
        }
      } // !isValidFont (3)
    } // !isValidFont (2)
  } // !isValidFont (1)
  else if(!isValidFont && findFallbackFont)
  {
    // Find a fallback-font.
    fontId = fontClient.FindFallbackFont(character, currentFontDescription, currentFontPointSize, false);

    if(0u == fontId)
    {
      fontId = fontClient.FindDefaultFont(character, currentFontPointSize);
    }
    isValidFont = true;
  }
}
} // unnamed namespace

bool ValidateFontsPerScript::IsValidFont(FontId fontId) const
{
  for(Vector<FontId>::ConstIterator it = mValidFonts.Begin(), endIt = mValidFonts.End(); it != endIt; ++it)
  {
    if(fontId == *it)
    {
      return true;
    }
  }

  return false;
}
void ValidateFontsPerScript::Cache(FontId fontId)
{
  mValidFonts.PushBack(fontId);
  return;
}

FontId DefaultFonts::FindFont(TextAbstraction::FontClient&            fontClient,
                              const TextAbstraction::FontDescription& description, PointSize26Dot6 size,
                              Character character) const
{
  for(std::vector<CacheItem>::const_iterator it = mFonts.begin(), endIt = mFonts.end(); it != endIt; ++it)
  {
    const CacheItem& item = *it;

    if(((TextAbstraction::FontWeight::NONE == description.weight) ||
        (description.weight == item.description.weight)) &&
       ((TextAbstraction::FontWidth::NONE == description.width) || (description.width == item.description.width)) &&
       ((TextAbstraction::FontSlant::NONE == description.slant) || (description.slant == item.description.slant)) &&
       (size == fontClient.GetPointSize(item.fontId)) &&
       (description.family.empty() || (description.family == item.description.family)) &&
       fontClient.IsCharacterSupportedByFont(item.fontId, character))
    {
      return item.fontId;
    }
  }

  return 0u;
}

void DefaultFonts::Cache(const TextAbstraction::FontDescription& description, FontId fontId)
{
  CacheItem item;
  item.description = description;
  item.fontId      = fontId;
  mFonts.push_back(item);

  return;
}

FontId MultilanguageSupport::FindCachedFontId(const TextAbstraction::FontDescription& fontDescription,
                                              TextAbstraction::PointSize26Dot6        pointSize,
                                              TextAbstraction::FaceIndex              faceIndex,
                                              std::size_t                             variationsMapHash)
{
  for(auto it = mFontIdLookupCache.begin(), endIt = mFontIdLookupCache.end(); it != endIt; ++it)
  {
    if(IsSameFontIdLookupCacheItem(*it, fontDescription, pointSize, faceIndex, variationsMapHash))
    {
      const FontId fontId = it->fontId;

      if((it + 1) != endIt)
      {
        FontIdLookupCacheItem item = std::move(*it);
        mFontIdLookupCache.erase(it);
        mFontIdLookupCache.push_back(std::move(item));
      }
      return fontId;
    }
  }

  return 0u;
}

void MultilanguageSupport::CacheFontId(const TextAbstraction::FontDescription& fontDescription,
                                       TextAbstraction::PointSize26Dot6        pointSize,
                                       TextAbstraction::FaceIndex              faceIndex,
                                       std::size_t                             variationsMapHash,
                                       FontId                                  fontId)
{
  if(0u == fontId)
  {
    return;
  }

  for(auto& item : mFontIdLookupCache)
  {
    if(IsSameFontIdLookupCacheItem(item, fontDescription, pointSize, faceIndex, variationsMapHash))
    {
      item.fontId = fontId;
      return;
    }
  }

  if(mFontIdLookupCache.size() >= MAX_FONT_ID_LOOKUP_CACHE_SIZE)
  {
    mFontIdLookupCache.erase(mFontIdLookupCache.begin());
  }

  mFontIdLookupCache.emplace_back();
  StoreFontIdLookupCacheItem(mFontIdLookupCache.back(), fontDescription, pointSize, faceIndex, variationsMapHash, fontId);
}

MultilanguageSupport::MultilanguageSupport(bool connectLocaleChangedSignal)
: mICU(),
  mDefaultFontPerScriptCache(),
  mValidFontsPerScriptCache(),
  mFontIdLookupCache(),
  mLocale(),
  mIsICUEnabled(false),
  mIsICULineBreakNeededForLocale(false)
{
  // Initializes the default font cache to zero (invalid font).
  // Reserves space to cache the default fonts and access them with the script as an index.
  mDefaultFontPerScriptCache.Resize(TextAbstraction::GetNumberOfScripts(), NULL);

  // Initializes the valid fonts cache to NULL (no valid fonts).
  // Reserves space to cache the valid fonts and access them with the script as an index.
  mValidFontsPerScriptCache.Resize(TextAbstraction::GetNumberOfScripts(), NULL);

  mLocale = Integration::LocaleContext::GetLocaleName();

  // Check environment variable for DALI_TEXT_ENABLE_ICU.
  auto enableICUstring = Dali::EnvironmentVariable::GetEnvironmentVariable(DALI_TEXT_ENABLE_ICU);
  int  enableICU       = enableICUstring ? std::atoi(enableICUstring) : DEFAULT_ENABLE_ICU;
  if(enableICU == 1)
  {
    mIsICUEnabled                  = true;
    mIsICULineBreakNeededForLocale = IsICULineBreakNeededForLocale();
    mICU                           = TextAbstraction::ICU::New();
  }

  if(connectLocaleChangedSignal && Dali::Adaptor::IsAvailable())
  {
    Dali::Adaptor::Get().LocaleChangedSignal().Connect(this, &MultilanguageSupport::OnLocaleChanged);
  }
}

MultilanguageSupport::~MultilanguageSupport()
{
  // Destroy the default font per script cache.
  for(Vector<DefaultFonts*>::Iterator it    = mDefaultFontPerScriptCache.Begin(),
                                      endIt = mDefaultFontPerScriptCache.End();
      it != endIt; ++it)
  {
    delete *it;
  }

  // Destroy the valid fonts per script cache.
  for(Vector<ValidateFontsPerScript*>::Iterator it    = mValidFontsPerScriptCache.Begin(),
                                                endIt = mValidFontsPerScriptCache.End();
      it != endIt; ++it)
  {
    delete *it;
  }
}

void MultilanguageSupport::OnLocaleChanged(std::string locale)
{
  SetLocale(locale);
  ClearCache();
}

void MultilanguageSupport::ClearCache()
{
  for(Vector<DefaultFonts*>::Iterator it    = mDefaultFontPerScriptCache.Begin(),
                                      endIt = mDefaultFontPerScriptCache.End();
      it != endIt; ++it)
  {
    delete *it;
  }

  for(Vector<ValidateFontsPerScript*>::Iterator it    = mValidFontsPerScriptCache.Begin(),
                                                endIt = mValidFontsPerScriptCache.End();
      it != endIt; ++it)
  {
    delete *it;
  }

  mDefaultFontPerScriptCache.Clear();
  mValidFontsPerScriptCache.Clear();
  mFontIdLookupCache.clear();

  mDefaultFontPerScriptCache.Resize(TextAbstraction::GetNumberOfScripts(), NULL);
  mValidFontsPerScriptCache.Resize(TextAbstraction::GetNumberOfScripts(), NULL);
}

const std::string& MultilanguageSupport::GetLocale()
{
  return mLocale;
}

void MultilanguageSupport::SetLocale(const std::string& locale)
{
  mLocale                        = locale;
  mIsICULineBreakNeededForLocale = IsICULineBreakNeededForLocale();
}

bool MultilanguageSupport::IsICULineBreakNeeded()
{
  return mIsICUEnabled && mIsICULineBreakNeededForLocale;
}

void MultilanguageSupport::UpdateICULineBreak(const std::string& text, TextAbstraction::Length numberOfCharacters,
                                              TextAbstraction::LineBreakInfo* breakInfo)
{
  if(mIsICUEnabled && mICU)
  {
    mICU.UpdateLineBreakInfoByLocale(text, numberOfCharacters, mLocale.c_str(), breakInfo);
  }
}

Text::MultilanguageSupport MultilanguageSupport::Get()
{
  Text::MultilanguageSupport multilanguageSupportHandle;

  SingletonService service(SingletonService::Get());
  if(service)
  {
    // Check whether the singleton is already created
    Dali::BaseHandle handle = service.GetSingleton(gSingletonTypeInfoId);
    if(handle)
    {
      // If so, downcast the handle
      MultilanguageSupport* impl = static_cast<Internal::MultilanguageSupport*>(handle.GetObjectPtr());
      multilanguageSupportHandle = Text::MultilanguageSupport(impl);
    }
    else // create and register the object
    {
      multilanguageSupportHandle = Text::MultilanguageSupport(MultilanguageSupport::NewForBaseHandle());
      service.Register(gSingletonTypeInfoId, multilanguageSupportHandle);
    }
  }

  return multilanguageSupportHandle;
}

void MultilanguageSupport::SetScripts(const Vector<Character>& text, CharacterIndex startIndex,
                                      Length numberOfCharacters, Vector<ScriptRun>& scripts)
{
  if(0u == numberOfCharacters)
  {
    // Nothing to do if there are no characters.
    return;
  }

  // Find the first index where to insert the script.
  ScriptRunIndex scriptIndex = 0u;
  if(0u != startIndex)
  {
    for(Vector<ScriptRun>::ConstIterator it = scripts.Begin(), endIt = scripts.End(); it != endIt; ++it, ++scriptIndex)
    {
      const ScriptRun& run = *it;
      if(startIndex < run.characterRun.characterIndex + run.characterRun.numberOfCharacters)
      {
        // Run found.
        break;
      }
    }
  }

  // Stores the current script run.
  ScriptRun currentScriptRun;
  currentScriptRun.characterRun.characterIndex     = startIndex;
  currentScriptRun.characterRun.numberOfCharacters = 0u;
  currentScriptRun.script                          = TextAbstraction::UNKNOWN;

  // Reserve some space to reduce the number of reallocations.
  scripts.Reserve(text.Count() << 2u);

  // Whether the first valid script needs to be set.
  bool isFirstScriptToBeSet = true;

  // Whether the first valid script is a right to left script.
  bool isParagraphRTL = false;

  // Whether there is an RTL marker in the invalid script.
  // This variable was added to solve the problem that marquee does not work properly when there are only RTL Marker
  // and LTR Text.
  bool hasRTLMarker = false;

  // Count the number of characters which are valid for all scripts. i.e. white spaces or '\n'.
  Length numberOfAllScriptCharacters = 0u;

  // Pointers to the text buffer.
  const Character* const textBuffer = text.Begin();

  // Initialize whether is right to left direction
  currentScriptRun.isRightToLeft = false;

  // Traverse all characters and set the scripts.
  const Length lastCharacter = startIndex + numberOfCharacters - 1u;

  bool   isEmojiSequenceActive = false;
  Length emojiSequenceEndIndex = 0u;
  Script emojiSequenceScript   = TextAbstraction::UNKNOWN;

  auto resolveEmojiSequenceScript = [&](Length characterIndex, Script characterScript) -> Script
  {
    if(!isEmojiSequenceActive || characterIndex > emojiSequenceEndIndex)
    {
      Length sequenceLength = 0u;
      Script sequenceScript = characterScript;

      isEmojiSequenceActive = GetEmojiSequence(textBuffer, characterIndex, lastCharacter, characterScript,
                                               sequenceLength, sequenceScript);
      if(isEmojiSequenceActive)
      {
        emojiSequenceEndIndex = characterIndex + sequenceLength - 1u;
        emojiSequenceScript   = sequenceScript;
      }
    }

    return (isEmojiSequenceActive && characterIndex <= emojiSequenceEndIndex) ? emojiSequenceScript : characterScript;
  };

  for(Length index = startIndex; index <= lastCharacter; ++index)
  {
    Character character = *(textBuffer + index);

    // Get the script of the character.
    Script script                    = TextAbstraction::GetCharacterScript(character);
    script                           = resolveEmojiSequenceScript(index, script);
    const bool isInsideEmojiSequence = isEmojiSequenceActive && index <= emojiSequenceEndIndex;

    // Some characters (like white spaces) are valid for many scripts. The rules to set a script
    // for them are:
    // - If they are at the begining of a paragraph they get the script of the first character with
    //   a defined script. If they are at the end, they get the script of the last one.
    // - If they are between two scripts with the same direction, they get the script of the previous
    //   character with a defined script. If the two scripts have different directions, they get the
    //   script of the first character of the paragraph with a defined script.

    // Skip those characters valid for many scripts like white spaces or '\n'.
    bool endOfText = index > lastCharacter;

    // Handle all Emoji Sequence cases
    if(!isInsideEmojiSequence && IsNewSequence(textBuffer, currentScriptRun.script, index, lastCharacter, script))
    {
      AddCurrentScriptAndCreatNewScript(script, false, false, currentScriptRun, numberOfAllScriptCharacters, scripts,
                                        scriptIndex);
    }
    else if(!isInsideEmojiSequence && IsScriptChangedToFollowSequence(currentScriptRun.script, character, script))
    {
      // To guarantee behavior of VARIATION_SELECTOR_15.
      if(currentScriptRun.script != TextAbstraction::EMOJI_TEXT)
      {
        currentScriptRun.script = script;
      }
    }
    else if(IsOneOfEmojiScripts(currentScriptRun.script) && (TextAbstraction::COMMON == script))
    {
      // Emojis doesn't mix well with characters common to all scripts. Insert the emoji run.
      AddCurrentScriptAndCreatNewScript(TextAbstraction::UNKNOWN, false, false, currentScriptRun,
                                        numberOfAllScriptCharacters, scripts, scriptIndex);
    }

    while(!endOfText && (TextAbstraction::COMMON == script))
    {
      // Check if whether is right to left markup and Keeps true if the previous value was true.
      currentScriptRun.isRightToLeft = currentScriptRun.isRightToLeft || TextAbstraction::IsRightToLeftMark(character);
      hasRTLMarker                   = hasRTLMarker || TextAbstraction::IsRightToLeftMark(character);

      // Count all these characters to be added into a script.
      ++numberOfAllScriptCharacters;

      if(TextAbstraction::IsNewParagraph(character))
      {
        // The character is a new paragraph.
        // To know when there is a new paragraph is needed because if there is a white space
        // between two scripts with different directions, it is added to the script with
        // the same direction than the first script of the paragraph.
        isFirstScriptToBeSet = true;

        AddCurrentScriptAndCreatNewScript(TextAbstraction::UNKNOWN, false, false, currentScriptRun,
                                          numberOfAllScriptCharacters, scripts, scriptIndex);
      }

      // Get the next character.
      ++index;
      endOfText = index > lastCharacter;
      if(!endOfText)
      {
        character                                   = *(textBuffer + index);
        script                                      = TextAbstraction::GetCharacterScript(character);
        script                                      = resolveEmojiSequenceScript(index, script);
        const bool isInsideEmojiSequenceInCommonRun = isEmojiSequenceActive && index <= emojiSequenceEndIndex;

        // Handle all Emoji Sequence cases
        if(!isInsideEmojiSequenceInCommonRun &&
           IsNewSequence(textBuffer, currentScriptRun.script, index, lastCharacter, script))
        {
          AddCurrentScriptAndCreatNewScript(script, false, false, currentScriptRun, numberOfAllScriptCharacters,
                                            scripts, scriptIndex);
        }
        else if(!isInsideEmojiSequenceInCommonRun &&
                IsScriptChangedToFollowSequence(currentScriptRun.script, character, script))
        {
          currentScriptRun.script = script;
        }
      }
    } // end while( !endOfText && ( TextAbstraction::COMMON == script ) )

    if(endOfText)
    {
      // Last characters of the text are 'white spaces'.
      // There is nothing else to do. Just add the remaining characters to the last script after this bucle.
      break;
    }

    // Check if it is the first character of a paragraph.
    if(isFirstScriptToBeSet && (TextAbstraction::UNKNOWN != script) && (TextAbstraction::COMMON != script) &&
       (TextAbstraction::EMOJI != script) && (TextAbstraction::EMOJI_TEXT != script) &&
       (TextAbstraction::EMOJI_COLOR != script) && (!TextAbstraction::IsSymbolScript(script)))
    {
      // Sets the direction of the first valid script.
      isParagraphRTL       = currentScriptRun.isRightToLeft || TextAbstraction::IsRightToLeftScript(script);
      isFirstScriptToBeSet = false;
    }

    // If the current script run is ASCII_DIGITS and character is colon, include the colon in the same script run.
    // TODO : Use the same script for all ASCII_DIGITS and ASCII_PS.
    bool isColonCase = (character == UTF32_COLON) && (TextAbstraction::ASCII_DIGITS == currentScriptRun.script) &&
                       (TextAbstraction::COMMON != script);

    if((script != currentScriptRun.script) && (TextAbstraction::COMMON != script) && !isColonCase)
    {
      // Current run needs to be stored and a new one initialized.

      if((isParagraphRTL == TextAbstraction::IsRightToLeftScript(currentScriptRun.script)) &&
         (TextAbstraction::UNKNOWN != currentScriptRun.script))
      {
        // Previous script has the same direction than the first script of the paragraph.
        // All the previously skipped characters need to be added to the previous script before it's stored.
        currentScriptRun.characterRun.numberOfCharacters += numberOfAllScriptCharacters;
        numberOfAllScriptCharacters = 0u;
      }
      else if((TextAbstraction::IsRightToLeftScript(currentScriptRun.script) ==
               TextAbstraction::IsRightToLeftScript(script)) &&
              (TextAbstraction::UNKNOWN != currentScriptRun.script))
      {
        // Current script and previous one have the same direction.
        // All the previously skipped characters need to be added to the previous script before it's stored.
        currentScriptRun.characterRun.numberOfCharacters += numberOfAllScriptCharacters;
        numberOfAllScriptCharacters = 0u;
      }
      else if((TextAbstraction::UNKNOWN == currentScriptRun.script) &&
              (TextAbstraction::IsSymbolOrEmojiOrTextScript(script)))
      {
        currentScriptRun.characterRun.numberOfCharacters += numberOfAllScriptCharacters;
        numberOfAllScriptCharacters = 0u;
      }

      // Adds the white spaces which are at the begining of the script.
      numberOfAllScriptCharacters++;
      AddCurrentScriptAndCreatNewScript(script, hasRTLMarker ? true : TextAbstraction::IsRightToLeftScript(script),
                                        true, currentScriptRun, numberOfAllScriptCharacters, scripts, scriptIndex);

      hasRTLMarker = false;
    }
    else
    {
      if(TextAbstraction::UNKNOWN != currentScriptRun.script)
      {
        // Adds white spaces between characters.
        currentScriptRun.characterRun.numberOfCharacters += numberOfAllScriptCharacters;
        numberOfAllScriptCharacters = 0u;
      }

      // Add one more character to the run.
      ++currentScriptRun.characterRun.numberOfCharacters;
    }
  }

  // Add remaining characters into the last script.
  currentScriptRun.characterRun.numberOfCharacters += numberOfAllScriptCharacters;

  if(0u != currentScriptRun.characterRun.numberOfCharacters)
  {
    // Store the last run.
    scripts.Insert(scripts.Begin() + scriptIndex, currentScriptRun);
    ++scriptIndex;
  }

  if(scriptIndex < scripts.Count())
  {
    // Update the indices of the next script runs.
    const ScriptRun& run                = *(scripts.Begin() + scriptIndex - 1u);
    CharacterIndex   nextCharacterIndex = run.characterRun.characterIndex + run.characterRun.numberOfCharacters;

    for(Vector<ScriptRun>::Iterator it = scripts.Begin() + scriptIndex, endIt = scripts.End(); it != endIt; ++it)
    {
      ScriptRun& scriptRun                  = *it;
      scriptRun.characterRun.characterIndex = nextCharacterIndex;
      nextCharacterIndex += scriptRun.characterRun.numberOfCharacters;
    }
  }
}

void MultilanguageSupport::ValidateFonts(TextAbstraction::FontClient& fontClient, const Vector<Character>& text,
                                         const Vector<ScriptRun>&                scripts,
                                         const Vector<FontDescriptionRun>&       fontDescriptions,
                                         const TextAbstraction::FontDescription& defaultFontDescription,
                                         TextAbstraction::PointSize26Dot6 defaultFontPointSize, float fontSizeScale,
                                         CharacterIndex startIndex, Length numberOfCharacters, Vector<FontRun>& fonts,
                                         Property::Map* variationsMapPtr)
{
  DALI_LOG_INFO(gLogFilter, Debug::General, "-->MultilanguageSupport::ValidateFonts\n");

  if(0u == numberOfCharacters)
  {
    DALI_LOG_INFO(gLogFilter, Debug::General, "<--MultilanguageSupport::ValidateFonts\n");
    // Nothing to do if there are no characters.
    return;
  }

  // Find the first index where to insert the font run.
  FontRunIndex fontIndex = 0u;
  if(0u != startIndex)
  {
    for(Vector<FontRun>::ConstIterator it = fonts.Begin(), endIt = fonts.End(); it != endIt; ++it, ++fontIndex)
    {
      const FontRun& run = *it;
      if(startIndex < run.characterRun.characterIndex + run.characterRun.numberOfCharacters)
      {
        // Run found.
        break;
      }
    }
  }

  // Traverse the characters and validate/set the fonts.

  // Get the caches.
  DefaultFonts**           defaultFontPerScriptCacheBuffer = mDefaultFontPerScriptCache.Begin();
  ValidateFontsPerScript** validFontsPerScriptCacheBuffer  = mValidFontsPerScriptCache.Begin();

  // Stores the validated font runs.
  fonts.Reserve(fontDescriptions.Count());

  // Initializes a validated font run.
  FontRun currentFontRun;
  currentFontRun.characterRun.characterIndex     = startIndex;
  currentFontRun.characterRun.numberOfCharacters = 0u;
  currentFontRun.fontId                          = 0u;
  currentFontRun.isBoldRequired                  = false;
  currentFontRun.isItalicRequired                = false;

  const Character* const textBuffer = text.Begin();

  // Iterators of the script runs.
  Vector<ScriptRun>::ConstIterator scriptRunIt             = scripts.Begin();
  Vector<ScriptRun>::ConstIterator scriptRunEndIt          = scripts.End();
  bool                             isNewParagraphCharacter = false;

  FontId                  currentFontId  = 0u;
  FontId                  previousFontId = 0u;
  TextAbstraction::Script previousScript = TextAbstraction::UNKNOWN;

  bool   hasForcedEmojiSequenceFont  = false;
  Length forcedEmojiSequenceEndIndex = 0u;
  FontId forcedEmojiSequenceFontId   = 0u;

  // Keep the fast path local first, then fall back to the support-owned cache cleared by ClearCache().
  LastFontIdLookupCache fontIdLookupCache;
  LastFontIdLookupCache fontIdWithoutBoldLookupCache;

  auto getCachedFontId = [this, &fontClient](LastFontIdLookupCache&                  lastCache,
                                             const TextAbstraction::FontDescription& fontDescription,
                                             TextAbstraction::PointSize26Dot6        pointSize,
                                             FaceIndex                               faceIndex,
                                             Property::Map*                          lookupVariationsMapPtr)
  {
    const std::size_t variationsMapHash = lookupVariationsMapPtr ? lookupVariationsMapPtr->GetHash() : 0u;
    if(lastCache.isValid &&
       IsSameFontIdLookupCacheItem(lastCache.item, fontDescription, pointSize, faceIndex, variationsMapHash))
    {
      return lastCache.item.fontId;
    }

    FontId fontId = FindCachedFontId(fontDescription, pointSize, faceIndex, variationsMapHash);
    if(0u == fontId)
    {
      fontId = fontClient.GetFontId(fontDescription, pointSize, faceIndex, lookupVariationsMapPtr);
      CacheFontId(fontDescription, pointSize, faceIndex, variationsMapHash, fontId);
    }

    lastCache.isValid = true;
    StoreFontIdLookupCacheItem(lastCache.item, fontDescription, pointSize, faceIndex, variationsMapHash, fontId);
    return fontId;
  };

  const auto* fontRunEnd        = fontDescriptions.End();
  const auto* fontDescriptionIt = fontDescriptions.Begin();
  const bool  disjointFontRuns  = std::adjacent_find(fontDescriptionIt, fontRunEnd,
                                                     [](const FontDescriptionRun& first, const FontDescriptionRun& second)
    {
    return first.characterRun.characterIndex + first.characterRun.numberOfCharacters > second.characterRun.characterIndex;
  }) == fontRunEnd;

  // For overlapping runs, the last active definition of each property wins.
  // Queue by original run order so nesting and out-of-order runs retain that precedence.
  constexpr size_t                                                           fontFieldCount = 5u;
  std::vector<const FontDescriptionRun*>                                     pendingRuns;
  std::array<std::priority_queue<const FontDescriptionRun*>, fontFieldCount> activeRuns;
  if(!disjointFontRuns)
  {
    for(auto it = fontDescriptions.Begin(); it != fontRunEnd; ++it)
    {
      pendingRuns.push_back(it);
    }
    std::sort(pendingRuns.begin(), pendingRuns.end(), [](const auto* first, const auto* second)
    {
      return first->characterRun.characterIndex < second->characterRun.characterIndex;
    });
  }
  auto                                           nextRun = pendingRuns.cbegin();
  std::array<FontDescriptionRun, fontFieldCount> overlappingRuns;

  CharacterIndex lastCharacter = startIndex + numberOfCharacters - 1u;
  for(Length index = startIndex; index <= lastCharacter; ++index)
  {
    // Get the current character.
    const Character character        = *(textBuffer + index);
    bool            isItalicRequired = false;
    bool            isBoldRequired   = false;

    // new description for current character
    TextAbstraction::FontDescription currentFontDescription;
    TextAbstraction::PointSize26Dot6 currentFontPointSize = defaultFontPointSize;
    bool                             isDefaultFont        = true;

    const auto* matchingBegin = fontDescriptionIt;
    const auto* matchingEnd   = fontRunEnd;
    if(disjointFontRuns)
    {
      while(fontDescriptionIt != fontRunEnd && index >= fontDescriptionIt->characterRun.characterIndex + fontDescriptionIt->characterRun.numberOfCharacters)
      {
        ++fontDescriptionIt;
      }
      matchingBegin = fontDescriptionIt;
      matchingEnd   = (fontDescriptionIt == fontRunEnd) ? fontRunEnd : fontDescriptionIt + 1;
    }
    else
    {
      while(nextRun != pendingRuns.cend() && (*nextRun)->characterRun.characterIndex <= index)
      {
        const auto*      run = *nextRun++;
        const std::array fields{bool(run->familyDefined), bool(run->weightDefined), bool(run->widthDefined),
                                bool(run->slantDefined), bool(run->sizeDefined)};
        for(size_t field = 0u; field < fontFieldCount; ++field)
        {
          if(fields[field])
          {
            activeRuns[field].push(run);
          }
        }
      }

      std::array<const FontDescriptionRun*, fontFieldCount> winners;
      auto                                                  winnerEnd = winners.begin();
      for(auto& queue : activeRuns)
      {
        while(!queue.empty() &&
              index - queue.top()->characterRun.characterIndex >= queue.top()->characterRun.numberOfCharacters)
        {
          queue.pop();
        }
        if(!queue.empty())
        {
          *winnerEnd++ = queue.top();
        }
      }

      if(winnerEnd != winners.begin())
      {
        // DevNote: Each of the five field queues contributes at most one entry, so winnerEnd stays within winners.
        // GCC 14 Release inlines std::sort's 16-element insertion path and reports an array-bounds error
        // for this smaller array. Sort the at-most-five entries directly to avoid that false positive.
        for(auto it = winners.begin() + 1; it != winnerEnd; ++it)
        {
          const auto* winner   = *it;
          auto        position = it;
          while(position != winners.begin() && winner < *(position - 1))
          {
            *position = *(position - 1);
            --position;
          }
          *position = winner;
        }
      }
      const auto uniqueEnd = std::unique(winners.begin(), winnerEnd);
      const auto end       = std::transform(winners.begin(), uniqueEnd, overlappingRuns.begin(), [](const auto* run)
            {
        return *run;
      });
      matchingBegin        = overlappingRuns.data();
      matchingEnd          = end;
    }
    MergeFontDescriptions(matchingBegin, matchingEnd, defaultFontDescription, defaultFontPointSize, fontSizeScale, index,
                          currentFontDescription, currentFontPointSize, isDefaultFont);

    // Get the font for the current character.
    FontId fontId = getCachedFontId(fontIdLookupCache,
                                    currentFontDescription,
                                    currentFontPointSize,
                                    0,
                                    variationsMapPtr);

    currentFontId = fontId;

    // Prevent double-bolding from both markup and style
    bool isFontChangedByBold = false;

    if(currentFontDescription.weight == TextAbstraction::FontWeight::BOLD)
    {
      TextAbstraction::FontDescription currentFontDescriptionWithoutBold =
        TextAbstraction::FontDescription(currentFontDescription);
      currentFontDescriptionWithoutBold.weight = TextAbstraction::FontWeight::NORMAL;

      FontId fontIdWithoutBold = getCachedFontId(fontIdWithoutBoldLookupCache,
                                                 currentFontDescriptionWithoutBold,
                                                 currentFontPointSize,
                                                 0,
                                                 nullptr);
      if(fontId != fontIdWithoutBold)
      {
        // If a font is already changed by the bold feature, do not let Freetype further embolden it.
        isFontChangedByBold = true;
      }
    }
    // Get the script for the current character.
    Script script = GetScript(index, scriptRunIt, scriptRunEndIt);

#ifdef DEBUG_ENABLED
    if(gLogFilter->IsEnabledFor(Debug::Verbose))
    {
      Dali::TextAbstraction::FontDescription description;
      fontClient.GetDescription(fontId, description);

      DALI_LOG_INFO(gLogFilter, Debug::Verbose, "  Initial font set\n  Character : %x, Script : %s, Font : %s \n",
                    character, Dali::TextAbstraction::ScriptName[script], description.path.c_str());
    }
#endif

    // Validate whether the current character is supported by the given font.
    bool isValidFont = false;

    // Check first in the cache of default fonts per script and size.

    FontId        cachedDefaultFontId  = 0u;
    DefaultFonts* defaultFonts         = NULL;
    const bool    useFallbackFontCache = TextAbstraction::EMOJI != script;
    if(useFallbackFontCache)
    {
      defaultFonts = *(defaultFontPerScriptCacheBuffer + script);
      if(NULL != defaultFonts)
      {
        // This cache stores fall-back fonts.
        cachedDefaultFontId = defaultFonts->FindFont(fontClient, currentFontDescription, currentFontPointSize, character);
      }
    }
    // Whether the cached default font is valid.
    const bool isValidCachedDefaultFont = 0u != cachedDefaultFontId;

    // The font is valid if it matches with the default one for the current script and size and it's different than
    // zero.
    isValidFont = isValidCachedDefaultFont && (fontId == cachedDefaultFontId);

    if(isValidFont)
    {
      // Check if the font supports the character.
      isValidFont = fontClient.IsCharacterSupportedByFont(fontId, character);
    }

    bool isEmojiScript = IsOneOfEmojiScripts(script);
    bool isZWJ         = TextAbstraction::IsZeroWidthJoiner(character);

    if(hasForcedEmojiSequenceFont && index > forcedEmojiSequenceEndIndex)
    {
      hasForcedEmojiSequenceFont = false;
      forcedEmojiSequenceFontId  = 0u;
    }

    if(!hasForcedEmojiSequenceFont && isEmojiScript)
    {
      KeycapSequenceInfo keycapSequenceInfo;
      if(GetKeycapSequenceInfo(textBuffer, index, lastCharacter, keycapSequenceInfo))
      {
        if(keycapSequenceInfo.hasColorSelector || !keycapSequenceInfo.hasTextSelector)
        {
          forcedEmojiSequenceFontId =
            FindColorEmojiFontForSequence(fontClient, currentFontDescription, currentFontPointSize);
        }
        else if(TextAbstraction::EMOJI_TEXT == script)
        {
          forcedEmojiSequenceFontId =
            FindTextFontForKeycapSequence(fontClient,
                                          textBuffer,
                                          index,
                                          keycapSequenceInfo.length,
                                          fontId,
                                          currentFontDescription,
                                          currentFontPointSize);
        }

        hasForcedEmojiSequenceFont = 0u != forcedEmojiSequenceFontId;
        if(hasForcedEmojiSequenceFont)
        {
          forcedEmojiSequenceEndIndex = index + keycapSequenceInfo.length - 1u;
        }
      }
    }
    const bool useForcedEmojiSequenceFont =
      hasForcedEmojiSequenceFont && index <= forcedEmojiSequenceEndIndex && 0u != forcedEmojiSequenceFontId;
    if(useForcedEmojiSequenceFont)
    {
      fontId      = forcedEmojiSequenceFontId;
      isValidFont = true;
    }

    if(!useForcedEmojiSequenceFont &&
       (previousScript == script) && (isZWJ || (isEmojiScript && TextAbstraction::EMOJI != script)))
    {
      // This sequence should use the previous font.
      if(CanReusePreviousEmojiFont(fontClient, previousFontId, character))
      {
        fontId      = previousFontId;
        isValidFont = true;
      }
    }

    if(TextAbstraction::IsSpace(character) && TextAbstraction::HasLigatureMustBreak(script) &&
       isValidCachedDefaultFont && (isDefaultFont || (currentFontId == previousFontId)))
    {
      fontId      = cachedDefaultFontId;
      isValidFont = true;
    }

    bool findFallbackFont = false;
    if(TextAbstraction::IsEmojiVariationSequences(character) && !TextAbstraction::IsASCIIDigits(character) &&
       !TextAbstraction::IsASCIIPS(character))
    {
      if(index + 1 <= lastCharacter)
      {
        const Character nextCharacter = *(textBuffer + index + 1);
        findFallbackFont =
          (!TextAbstraction::IsEmojiPresentationSelector(nextCharacter) &&
           !TextAbstraction::IsTextPresentationSelector(nextCharacter) &&
           !TextAbstraction::IsZeroWidthJoiner(nextCharacter) && !TextAbstraction::IsEmojiModifier(nextCharacter));
      }
      else if(index == lastCharacter)
      {
        findFallbackFont = true;
      }
    }

    // This is valid after CheckFontSupportsCharacter();
    bool isCommonScript = false;

    // If the given font is not valid, it means either:
    // - there is no cached font for the current script yet or,
    // - the user has set a different font than the default one for the current script or,
    // - the platform default font is different than the default font for the current script.

    // Need to check if the given font supports the current character.
    CheckFontSupportsCharacter(isValidFont, isCommonScript, character, validFontsPerScriptCacheBuffer, script, fontId,
                               fontClient, isValidCachedDefaultFont, cachedDefaultFontId, currentFontDescription,
                               currentFontPointSize, defaultFontPerScriptCacheBuffer, findFallbackFont,
                               useFallbackFontCache);

    if(TextAbstraction::EMOJI_TEXT == script && (!isValidFont || fontClient.IsColorFont(fontId)))
    {
      const FontId textFontId =
        FindTextPresentationFontForCharacter(fontClient, character, currentFontDescription, currentFontPointSize);
      if(0u != textFontId)
      {
        fontId      = textFontId;
        isValidFont = true;
      }
    }

    if(isEmojiScript && (previousScript != script))
    {
      // New Emoji sequence should select font according to the variation selector (VS15 or VS16).
      if(0u != currentFontRun.characterRun.numberOfCharacters)
      {
        // Store the font run.
        fonts.Insert(fonts.Begin() + fontIndex, currentFontRun);
        ++fontIndex;
      }

      // Initialize the new one.
      currentFontRun.characterRun.characterIndex =
        currentFontRun.characterRun.characterIndex + currentFontRun.characterRun.numberOfCharacters;
      currentFontRun.characterRun.numberOfCharacters = 0u;
      currentFontRun.fontId                          = fontId;
      currentFontRun.isItalicRequired                = false;
      currentFontRun.isBoldRequired                  = false;

      if(!useForcedEmojiSequenceFont &&
         (TextAbstraction::IsEmojiColorScript(script) || TextAbstraction::IsEmojiTextScript(script)))
      {
        bool       isModifiedByVariationSelector = false;
        GlyphIndex glyphIndexChar                = fontClient.GetGlyphIndex(fontId, character);
        GlyphIndex glyphIndexCharByVS =
          fontClient.GetGlyphIndex(fontId, character, Text::GetVariationSelectorByScript(script));

        isModifiedByVariationSelector = glyphIndexChar != glyphIndexCharByVS;

        if(isModifiedByVariationSelector)
        {
          FontId requestedFontId = 0u;
          if(TextAbstraction::IsEmojiTextScript(script))
          {
            requestedFontId =
              FindTextPresentationFontForCharacter(fontClient, character, currentFontDescription, currentFontPointSize);
          }
          else if(TextAbstraction::IsEmojiColorScript(script) &&
                  TextAbstraction::IsEmojiPresentationSelector(character))
          {
            if(IsEmojiScript(previousScript) && fontClient.IsColorFont(previousFontId))
            {
              requestedFontId = previousFontId;
            }
            else
            {
              // There are Color emoji fonts that do not have Variation Selector glyphs. Search for fonts using the
              // basic emoji unicode code point.
              requestedFontId =
                fontClient.FindFallbackFont(UTF32_EMOJI, currentFontDescription, currentFontPointSize, true);
            }
          }
          if(0u == requestedFontId)
          {
            requestedFontId = fontClient.FindDefaultFont(character, currentFontPointSize, IsEmojiColorScript(script));
          }
          if(0u != requestedFontId)
          {
            currentFontRun.fontId = fontId = requestedFontId;
            isValidFont                    = true;
          }
        }
      }
    }
#ifdef DEBUG_ENABLED
    if(gLogFilter->IsEnabledFor(Debug::Verbose))
    {
      Dali::TextAbstraction::FontDescription description;
      fontClient.GetDescription(fontId, description);
      DALI_LOG_INFO(gLogFilter, Debug::Verbose, "  Validated font set\n  Character : %x, Script : %s, Font : %s \n",
                    character, Dali::TextAbstraction::ScriptName[script], description.path.c_str());
    }
#endif
    if(!isValidFont && !isCommonScript)
    {
      Dali::TextAbstraction::FontDescription descriptionForLog;
      fontClient.GetDescription(fontId, descriptionForLog);
      DALI_LOG_RELEASE_INFO("Validated font set fail : Character : %x, Script : %s, Font : %s \n", character,
                            Dali::TextAbstraction::ScriptName[script], descriptionForLog.path.c_str());
    }

    // Whether bols style is required.
    isBoldRequired = (!isFontChangedByBold && (currentFontDescription.weight >= TextAbstraction::FontWeight::BOLD));

    // Whether italic style is required.
    isItalicRequired = (currentFontDescription.slant >= TextAbstraction::FontSlant::ITALIC);

    // The font is now validated.
    if((fontId != currentFontRun.fontId) || isNewParagraphCharacter ||
       // If font id is same as previous but style is diffrent, initialize new one
       ((fontId == currentFontRun.fontId) &&
        ((isBoldRequired != currentFontRun.isBoldRequired) || (isItalicRequired != currentFontRun.isItalicRequired))))
    {
      // Current run needs to be stored and a new one initialized.

      if(0u != currentFontRun.characterRun.numberOfCharacters)
      {
        // Store the font run.
        fonts.Insert(fonts.Begin() + fontIndex, currentFontRun);
        ++fontIndex;
      }

      // Initialize the new one.
      currentFontRun.characterRun.characterIndex =
        currentFontRun.characterRun.characterIndex + currentFontRun.characterRun.numberOfCharacters;
      currentFontRun.characterRun.numberOfCharacters = 0u;
      currentFontRun.fontId                          = fontId;
      currentFontRun.isBoldRequired                  = isBoldRequired;
      currentFontRun.isItalicRequired                = isItalicRequired;
    }

    // Add one more character to the run.
    ++currentFontRun.characterRun.numberOfCharacters;

    // Whether the current character is a new paragraph character.
    isNewParagraphCharacter = TextAbstraction::IsNewParagraph(character);
    previousScript          = script;
    currentFontId           = fontId;
    previousFontId          = currentFontId;
  } // end traverse characters.

  if(0u != currentFontRun.characterRun.numberOfCharacters)
  {
    // Store the last run.
    fonts.Insert(fonts.Begin() + fontIndex, currentFontRun);
    ++fontIndex;
  }

  if(fontIndex < fonts.Count())
  {
    // Update the indices of the next font runs.
    const FontRun& run                = *(fonts.Begin() + fontIndex - 1u);
    CharacterIndex nextCharacterIndex = run.characterRun.characterIndex + run.characterRun.numberOfCharacters;

    for(Vector<FontRun>::Iterator it = fonts.Begin() + fontIndex, endIt = fonts.End(); it != endIt; ++it)
    {
      FontRun& fontRun = *it;

      fontRun.characterRun.characterIndex = nextCharacterIndex;
      nextCharacterIndex += fontRun.characterRun.numberOfCharacters;
    }
  }

  DALI_LOG_INFO(gLogFilter, Debug::General, "<--MultilanguageSupport::ValidateFonts\n");
}

void MultilanguageSupport::AddCurrentScriptAndCreatNewScript(const Script requestedScript, const bool isRightToLeft,
                                                             const bool         addScriptCharactersToNewScript,
                                                             ScriptRun&         currentScriptRun,
                                                             Length&            numberOfAllScriptCharacters,
                                                             Vector<ScriptRun>& scripts, ScriptRunIndex& scriptIndex)
{
  // Add the pending characters to the current script
  currentScriptRun.characterRun.numberOfCharacters +=
    (addScriptCharactersToNewScript ? 0u : numberOfAllScriptCharacters);

  // In-case the current script is empty then no need to add it for scripts
  if(0u != currentScriptRun.characterRun.numberOfCharacters)
  {
    // Store the script run.
    scripts.Insert(scripts.Begin() + scriptIndex, currentScriptRun);
    ++scriptIndex;
  }

  // Initialize the new one by the requested script
  currentScriptRun.characterRun.characterIndex =
    currentScriptRun.characterRun.characterIndex + currentScriptRun.characterRun.numberOfCharacters;
  currentScriptRun.characterRun.numberOfCharacters =
    (addScriptCharactersToNewScript ? numberOfAllScriptCharacters : 0u);
  currentScriptRun.script     = requestedScript;
  numberOfAllScriptCharacters = 0u;
  // Initialize whether is right to left direction
  currentScriptRun.isRightToLeft = isRightToLeft;
}

bool MultilanguageSupport::IsICULineBreakNeededForLocale()
{
  return mLocale == THAILAND_LOCALE_CODE;
}

} // namespace Internal

} // namespace Text

} // namespace Toolkit

} //namespace DALI_NAMESPACE
