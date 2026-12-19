#include "ensemble_list_filter_proxy.h"

#include <QGuiApplication>
#include <QPixmap>
#include <QStandardItemModel>
#include <cstdio>

namespace
{
bool check(const char* const iName, const bool iCondition)
{
  if (!iCondition)
  {
    std::fprintf(stderr, "FAILED: %s\n", iName);
  }
  return iCondition;
}

void add_row(QStandardItemModel& ioModel, const QString& iCh, const QString& iSL, const QString& iName, const QString& iEId, const QString& iNote)
{
  ioModel.appendRow({ new QStandardItem(iCh), new QStandardItem(iSL), new QStandardItem(iName), new QStandardItem(iEId), new QStandardItem(iNote) });
}

constexpr i32 cNoteCol = 4;
} // namespace

int main(int argc, char** argv)
{
  QGuiApplication app(argc, argv); // QIcon needs a GUI application

  QStandardItemModel model;
  add_row(model, "5C", "2", "DR Deutschland", "10BC", "Good reception with roof antenna only");
  add_row(model, "11D", "3", "Bayern Süd", "1D01", "");
  add_row(model, "12A", "0", "", "", "short note");
  model.setHorizontalHeaderLabels({ "Ch", "SL", "Ensemble\nName", "EId", "Note" });

  EnsembleListFilterProxy proxy;
  proxy.setSourceModel(&model);
  proxy.set_ignored_columns({ 1 }); // the scan level column
  proxy.set_note_column(cNoteCol);
  bool ok = true;

  ok &= check("empty filter shows all rows", proxy.rowCount() == 3);

  proxy.set_filter_text("deutsch");
  ok &= check("case-insensitive match in name column", proxy.rowCount() == 1);
  ok &= check("matched row is 5C", proxy.data(proxy.index(0, 0)).toString() == "5C");

  proxy.set_filter_text("1d");
  ok &= check("match in channel and EId columns", proxy.rowCount() == 1 && proxy.data(proxy.index(0, 0)).toString() == "11D");

  proxy.set_filter_text("1");
  ok &= check("substring matches multiple columns", proxy.rowCount() == 3);

  proxy.set_filter_text("0");
  ok &= check("ignored column is not filtered", proxy.rowCount() == 2); // row 12A has "0" only in the ignored column

  proxy.set_filter_text("  süd ");
  ok &= check("filter text is trimmed", proxy.rowCount() == 1);

  proxy.set_filter_text("xyz");
  ok &= check("no match shows no rows", proxy.rowCount() == 0);

  proxy.set_filter_text("");
  ok &= check("cleared filter shows all rows", proxy.rowCount() == 3);

  proxy.set_filter_text("0");
  proxy.set_ignored_columns({});
  ok &= check("changing ignored column refilters", proxy.rowCount() == 3);

  proxy.set_ignored_columns({ 1, 3 });
  ok &= check("multiple ignored columns", proxy.rowCount() == 0); // "0" is only in the SL and EId columns

  proxy.set_filter_text("");
  proxy.sort(0); // 11D, 12A, 5C
  ok &= check("long note is shortened", proxy.data(proxy.index(2, cNoteCol)).toString() == "Good reception w...");
  ok &= check("tooltip shows full note", proxy.data(proxy.index(2, cNoteCol), Qt::ToolTipRole).toString() == "Good reception with roof antenna only");
  ok &= check("short note is not shortened", proxy.data(proxy.index(1, cNoteCol)).toString() == "short note");
  ok &= check("empty note has no tooltip", !proxy.data(proxy.index(0, cNoteCol), Qt::ToolTipRole).isValid());
  ok &= check("other columns unchanged", proxy.data(proxy.index(2, 2)).toString() == "DR Deutschland");

  QStandardItemModel noteBoundaryModel;
  add_row(noteBoundaryModel, "", "", "", "", "1234567890123456");
  add_row(noteBoundaryModel, "", "", "", "", "12345678901234567");
  EnsembleListFilterProxy noteBoundaryProxy;
  noteBoundaryProxy.setSourceModel(&noteBoundaryModel);
  noteBoundaryProxy.set_note_column(cNoteCol);
  ok &= check("note at display limit is not shortened", noteBoundaryProxy.data(noteBoundaryProxy.index(0, cNoteCol)).toString() == "1234567890123456");
  ok &= check("note beyond display limit is shortened", noteBoundaryProxy.data(noteBoundaryProxy.index(1, cNoteCol)).toString() == "1234567890123456...");
  ok &= check("shortened note tooltip shows full text", noteBoundaryProxy.data(noteBoundaryProxy.index(1, cNoteCol), Qt::ToolTipRole).toString() == "12345678901234567");

  proxy.set_filter_text("antenna");
  ok &= check("filter matches text beyond the shortened note", proxy.rowCount() == 1 && proxy.data(proxy.index(0, 0)).toString() == "5C");
  proxy.set_filter_text("");

  // the sort direction is shown as arrow in the header label of the sorted column
  i32 headerChangedCnt = 0;
  QObject::connect(&proxy, &QAbstractItemModel::headerDataChanged, [&headerChangedCnt]() { ++headerChangedCnt; });
  auto header = [&proxy](const i32 iCol) { return proxy.headerData(iCol, Qt::Horizontal).toString(); };

  proxy.sort(2, Qt::AscendingOrder);
  ok &= check("ascending arrow at sorted column", header(2) == "Ensemble\nName↓");
  ok &= check("no arrow at other columns", header(0) == "Ch" && header(4) == "Note");
  ok &= check("header change signaled on sort", headerChangedCnt == 1);

  proxy.sort(2, Qt::DescendingOrder);
  ok &= check("descending arrow at sorted column", header(2) == "Ensemble\nName↑");

  proxy.sort(0, Qt::AscendingOrder);
  ok &= check("arrow moved to new sorted column", header(0) == "Ch↓" && header(2) == "Ensemble\nName");
  ok &= check("header change signaled on each sort", headerChangedCnt == 3);
  const i32 srcRow = proxy.mapToSource(proxy.index(0, 0)).row();
  ok &= check("vertical header unchanged", proxy.headerData(0, Qt::Vertical) == model.headerData(srcRow, Qt::Vertical));

  // usage in the service list: columns Fav, Service, Ch, SId; the sorting is done by the database, the proxy only filters
  QStandardItemModel serviceModel;
  serviceModel.appendRow({ new QStandardItem("1"), new QStandardItem("Bayern 3"), new QStandardItem("11D"), new QStandardItem("4011") });
  serviceModel.appendRow({ new QStandardItem("0"), new QStandardItem("Ö1"), new QStandardItem("5C"), new QStandardItem("6201") });
  serviceModel.appendRow({ new QStandardItem("0"), new QStandardItem("Antenne Bayern"), new QStandardItem("12A"), new QStandardItem("D210") });
  serviceModel.setHorizontalHeaderLabels({ "Fav↓", "Service", "Ch", "SId" });

  EnsembleListFilterProxy serviceProxy;
  serviceProxy.setSourceModel(&serviceModel);
  serviceProxy.set_ignored_columns({ 0, 2, 3 }); // the favorite, channel and SId columns
  auto service = [&serviceProxy](const i32 iRow) { return serviceProxy.data(serviceProxy.index(iRow, 1)).toString(); };

  serviceProxy.set_filter_text("bayern");
  ok &= check("service: source order is kept", serviceProxy.rowCount() == 2 && service(0) == "Bayern 3" && service(1) == "Antenne Bayern");

  serviceProxy.set_filter_text("ö");
  ok &= check("service: case-insensitive umlaut match", serviceProxy.rowCount() == 1 && service(0) == "Ö1");

  serviceProxy.set_filter_text("5c");
  ok &= check("service: channel column is not filtered", serviceProxy.rowCount() == 0);

  serviceProxy.set_filter_text("0");
  ok &= check("service: favorite, channel and SId columns are not filtered", serviceProxy.rowCount() == 0);

  serviceProxy.set_filter_text("");
  ok &= check("service: header without sort arrow change", serviceProxy.headerData(0, Qt::Horizontal).toString() == "Fav↓");

  // row predicate (e.g. favorites only), alone and combined with the filter text
  const i32 numAll = serviceProxy.rowCount();
  serviceProxy.set_row_predicate([](const QAbstractItemModel* ipSrc, const i32 iSrcRow) { return ipSrc->data(ipSrc->index(iSrcRow, 0)).toString() == "1"; });
  i32 numFav = 0;
  for (i32 row = 0; row < serviceModel.rowCount(); ++row)
  {
    numFav += (serviceModel.data(serviceModel.index(row, 0)).toString() == "1" ? 1 : 0);
  }
  ok &= check("service: row predicate filters", serviceProxy.rowCount() == numFav && numFav < numAll);

  serviceProxy.set_filter_text("bayern");
  bool allFavBayern = true;
  for (i32 row = 0; row < serviceProxy.rowCount(); ++row)
  {
    allFavBayern &= service(row).contains("Bayern") && serviceProxy.data(serviceProxy.index(row, 0)).toString() == "1";
  }
  ok &= check("service: row predicate combined with filter text", allFavBayern);

  serviceProxy.set_filter_text("");
  serviceProxy.set_row_predicate({});
  ok &= check("service: predicate removed", serviceProxy.rowCount() == numAll);

  // decoration column (e.g. the country flag in front of the ITU code), the provider gets the cell text
  QPixmap flagPixmap(4, 3);
  flagPixmap.fill(Qt::red);
  const QIcon flagIcon(flagPixmap);
  QStringList providerTexts;
  proxy.set_decoration_column(3, [&flagIcon, &providerTexts](const QString& iCellText)
  {
    providerTexts << iCellText;
    return (iCellText == "10BC" ? flagIcon : QIcon());
  });
  proxy.sort(0); // 11D, 12A, 5C
  const QVariant decoKnown = proxy.data(proxy.index(2, 3), Qt::DecorationRole);
  ok &= check("decoration: icon of the provider is shown", decoKnown.canConvert<QIcon>() && decoKnown.value<QIcon>().cacheKey() == flagIcon.cacheKey());
  ok &= check("decoration: provider gets the cell text", providerTexts.contains("10BC"));
  ok &= check("decoration: null icon gives no decoration", !proxy.data(proxy.index(0, 3), Qt::DecorationRole).isValid());
  ok &= check("decoration: other columns have no decoration", !proxy.data(proxy.index(2, 2), Qt::DecorationRole).isValid());
  ok &= check("decoration: display text unchanged", proxy.data(proxy.index(2, 3)).toString() == "10BC");
  proxy.set_ignored_columns({ 1 }); // the decoration column 3 was ignored above
  proxy.set_filter_text("10bc");
  ok &= check("decoration: text filter unchanged", proxy.rowCount() == 1);
  proxy.set_filter_text("");

  // text mapper column (e.g. the frequency of a file shown as channel name with the frequency as tool tip)
  QStandardItemModel freqModel;
  add_row(freqModel, "225648", "", "", "", "");
  add_row(freqModel, "0", "", "", "", "");
  add_row(freqModel, "1452960", "", "", "", "");
  EnsembleListFilterProxy freqProxy;
  freqProxy.setSourceModel(&freqModel);
  freqProxy.set_text_mapper_column(0,
                                   [](const QString& iText) { return (iText == "225648" ? QString("12B") : iText == "1452960" ? QString("LA") : QString()); },
                                   [](const QString& iText) { return (iText == "0" ? QString() : "Frequency " + iText); });
  freqProxy.sort(0); // sorted by the original text: 0, 1452960, 225648
  ok &= check("mapper: display text is mapped", freqProxy.data(freqProxy.index(2, 0)).toString() == "12B");
  ok &= check("mapper: tool tip is mapped", freqProxy.data(freqProxy.index(2, 0), Qt::ToolTipRole).toString() == "Frequency 225648");
  ok &= check("mapper: empty tool tip gives no tool tip", !freqProxy.data(freqProxy.index(0, 0), Qt::ToolTipRole).isValid());
  ok &= check("mapper: sorting uses the original text", freqProxy.data(freqProxy.index(1, 0)).toString() == "LA");
  ok &= check("mapper: other columns unchanged", freqProxy.data(freqProxy.index(2, 1)).toString().isEmpty());
  freqProxy.set_filter_text("12b");
  ok &= check("mapper: filter matches mapped text", freqProxy.rowCount() == 1 && freqProxy.data(freqProxy.index(0, 0)).toString() == "12B");
  freqProxy.set_filter_text("1452");
  ok &= check("mapper: filter matches original text", freqProxy.rowCount() == 1 && freqProxy.data(freqProxy.index(0, 0)).toString() == "LA");
  freqProxy.set_filter_text("");
  freqProxy.set_text_mapper_column(-1, {}, {});
  ok &= check("mapper: removed mapper shows original text", freqProxy.data(freqProxy.index(2, 0)).toString() == "225648");

  if (!ok)
  {
    return 1;
  }

  std::printf("ensemble_list_filter_proxy_test passed\n");
  return 0;
}
