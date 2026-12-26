#pragma once

#include "decks/cards.hpp"
#include "maps/campus.hpp"

namespace sudo_game {

enum class ScaleSampleType { text, image, audio };
enum class ScaleColumn { move, extract, curate };
enum class ScaleInitStep { deploy, pack, recruit };

inline constexpr std::array<std::string_view, 3> scale_sample_types{
    "Text", "Image", "Audio"};
inline constexpr std::array<std::string_view, 3> scale_columns{
    "Move", "Battle then Extract", "Move or Curate"};
inline constexpr std::array<std::string_view, 3> scale_starter_tasks{
    "Assign Worker", "Queue Extraction", "Schedule Review"};
inline constexpr std::size_t scale_sample_count = 12;

struct ScaleSetup {
  NodeId home;
  NodeId site;
  bool operator==(const ScaleSetup &) const = default;
};

struct ScaleDeploy {
  NodeId node;
  std::size_t center;
  bool reverse;
};

struct ScalePack {
  std::size_t center;
};

struct ScaleRecruit {
  NodeId node;
  CardId card;
};

struct ScaleExtract {
  std::size_t task;
  NodeId node;
  std::optional<std::size_t> sample;
  std::optional<Seat> defender;
};

struct ScaleCurate {
  std::size_t task;
  NodeId node;
  std::vector<std::size_t> samples;
};

struct ScaleSchedule {
  std::vector<std::pair<CardId, ScaleColumn>> cards;
};

struct ScaleShiftTask {
  ScaleColumn from;
  std::size_t task;
  ScaleColumn to;
};

struct ScaleReturnSample {
  RegionId region;
};

struct ScaleCenter {
  std::optional<NodeId> node;
  std::size_t slot = 0;
  bool reverse = false;
  bool operator==(const ScaleCenter &) const = default;
};

struct ScaleSample {
  ScaleSampleType type;
  std::optional<std::size_t> value;
  std::optional<CampusLocation> location;
  bool exposed;
  bool operator==(const ScaleSample &) const = default;
};

struct ScaleTask {
  std::variant<ScaleColumn, CardId> card;
  bool used = false;
  bool operator==(const ScaleTask &) const = default;
};

struct ScaleView {
  std::array<ScaleSample, scale_sample_count> samples{};
  std::array<ScaleCenter, 3> centers{};
  std::array<std::vector<ScaleTask>, scale_columns.size()> workflow;
  std::array<std::size_t, scale_sample_types.size()> training{};
  ScaleInitStep init = ScaleInitStep::deploy;
  std::optional<ScaleColumn> workflow_column;
  bool scheduled = false;
  bool sync_drew = false;
  std::optional<Seat> bounty_responder;
  bool operator==(const ScaleView &) const = default;
};

ScaleSampleType scale_center_type(std::size_t center, bool reverse);

}  // namespace sudo_game
