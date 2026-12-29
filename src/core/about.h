#pragma once

#include <QString>

namespace civ {

enum class Language { English, German };

QString programName();
QString programVersion();
QString copyrightNotice();

// Independence and trademark notice, wording fixed by specification section 1.
QString independenceNotice(Language language);

} // namespace civ
