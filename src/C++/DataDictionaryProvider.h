/* -*- C++ -*- */

/****************************************************************************
** Copyright (c) 2001-2014
**
** This file is part of the QuickFIX FIX Engine
**
** This file may be distributed under the terms of the quickfixengine.org
** license as defined by quickfixengine.org and appearing in the file
** LICENSE included in the packaging of this file.
**
** This file is provided AS IS with NO WARRANTY OF ANY KIND, INCLUDING THE
** WARRANTY OF DESIGN, MERCHANTABILITY AND FITNESS FOR A PARTICULAR PURPOSE.
**
** See http://www.quickfixengine.org/LICENSE for licensing information.
**
** Contact ask@quickfixengine.org if any conditions of this licensing are
** not clear to you.
**
****************************************************************************/

#ifndef FIX_DATADICTIONARYPROVIDER_H
#define FIX_DATADICTIONARYPROVIDER_H

#ifdef _MSC_VER
#pragma warning(disable : 4503 4355 4786 4290)
#endif

#include "DataDictionary.h"
#include "Exceptions.h"
#include "Utility.h"

namespace FIX {
class BeginString;
class ApplVerID;

/**
 * Queries for DataDictionary based on appropriate version of %FIX.
 */

class DataDictionaryProvider {
public:
  DataDictionaryProvider() {}
  DataDictionaryProvider(const DataDictionaryProvider &copy);

  /// Use the given dictionary when there is none for a BeginString or ApplVerID
  explicit DataDictionaryProvider(const DataDictionary &defaultDataDictionary)
      : m_defaultDataDictionary(defaultDataDictionary) {}

  const DataDictionary &getSessionDataDictionary(const BeginString &beginString) const EXCEPT(DataDictionaryNotFound);

  const DataDictionary &getApplicationDataDictionary(const ApplVerID &applVerID) const EXCEPT(DataDictionaryNotFound);

  void addTransportDataDictionary(const BeginString &beginString, std::shared_ptr<DataDictionary>);
  void addApplicationDataDictionary(const ApplVerID &applVerID, std::shared_ptr<DataDictionary>);

  void addTransportDataDictionary(const BeginString &beginString, const std::string &path) {
    addTransportDataDictionary(beginString, std::shared_ptr<DataDictionary>(new DataDictionary(path)));
  }
  void addApplicationDataDictionary(const ApplVerID &applVerID, const std::string &path) {
    addApplicationDataDictionary(applVerID, std::shared_ptr<DataDictionary>(new DataDictionary(path)));
  }

private:
  std::map<std::string, std::shared_ptr<DataDictionary>> m_transportDictionaries;
  std::map<std::string, std::shared_ptr<DataDictionary>> m_applicationDictionaries;
  DataDictionary m_defaultDataDictionary;
};
} // namespace FIX

#endif // FIX_DATADICTIONARYPROVIDER_H
