"""Python verification mirror of paddy_field_monitor.ino on-device Gaussian Naive Bayes classifier."""

from dataclasses import dataclass
import math


@dataclass(frozen=True)
class RGBGaussianClass:
    label: str
    mean_r: float
    std_r: float
    mean_g: float
    std_g: float
    mean_b: float
    std_b: float
    prior: float = 0.5


SUBUR_MODEL = RGBGaussianClass("Tanah Sangat Subur", 230.02, 2.61, 288.70, 3.11, 257.12, 5.10, 0.5)
KURANG_SUBUR_MODEL = RGBGaussianClass("Tanah Kurang Subur", 156.28, 4.94, 183.36, 5.66, 162.68, 4.94, 0.5)


def gaussian_log_probability(x: float, mean: float, stddev: float) -> float:
    """Mirror gaussianLogProbability() from firmware/paddy_field_monitor.ino."""
    s = max(1.0, stddev)
    var = s * s
    exponent = -((x - mean) ** 2) / (2.0 * var)
    return exponent - math.log(math.sqrt(2.0 * math.pi * var))


def score_soil_classes(r: float, g: float, b: float) -> tuple[str, float, float]:
    """Return predicted label alongside log-posteriors for Subur vs Kurang Subur."""
    log_subur = (
        math.log(SUBUR_MODEL.prior)
        + gaussian_log_probability(r, SUBUR_MODEL.mean_r, SUBUR_MODEL.std_r)
        + gaussian_log_probability(g, SUBUR_MODEL.mean_g, SUBUR_MODEL.std_g)
        + gaussian_log_probability(b, SUBUR_MODEL.mean_b, SUBUR_MODEL.std_b)
    )
    log_kurang = (
        math.log(KURANG_SUBUR_MODEL.prior)
        + gaussian_log_probability(r, KURANG_SUBUR_MODEL.mean_r, KURANG_SUBUR_MODEL.std_r)
        + gaussian_log_probability(g, KURANG_SUBUR_MODEL.mean_g, KURANG_SUBUR_MODEL.std_g)
        + gaussian_log_probability(b, KURANG_SUBUR_MODEL.mean_b, KURANG_SUBUR_MODEL.std_b)
    )
    label = SUBUR_MODEL.label if log_subur > log_kurang else KURANG_SUBUR_MODEL.label
    return label, log_subur, log_kurang
